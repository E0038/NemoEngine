#include "Globals.h"
#include "ModuleUI.h"
#include <dxgi1_6.h>
#include <string>
#include <vector>
#include "Application.h"
#include "dx12/RenderTarget.h"
#include "core/Scene.h"
#include "dx12/ModuleD3D12.h"
#include "dx12/ModuleScenes.h"
#include "3rdParty/ImGuizmo/ImGuizmo.h"
#include "core/Model.h"
#include "dx12/ModuleCamera.h"

namespace
{
    struct HardwareInfo
    {
        WCHAR gpuName[128] = L"";
        SIZE_T dedicatedVideoMemory = 0;
        unsigned int processorCount = 0;
        ULONGLONG totalPhysicalMemory = 0;
    };

    HardwareInfo gHardwareInfo;
    //todo maybe compact all this booleans into binary flags.
    bool showHardwareInfo = false;
    bool showAbout = false;
    bool showSceneWindow = true;
    bool restoreLayout = false;
    bool showSceneOpt = true;

    struct GizmoState
    {
        ImGuizmo::OPERATION operation = ImGuizmo::ROTATE;
        ImGuizmo::MODE mode = ImGuizmo::WORLD;
    };

    GizmoState gizmoState;

    void EditTransform(ModuleUI::SceneOptions& options, const ImVec2& viewportPos, const ImVec2& viewportSize,
                       const Matrix& view, const Matrix& projection)
    {
        const float translation[3] = {options.translation.x, options.translation.y, options.translation.z};
        const float rotation[3] = {options.rotation.x, options.rotation.y, options.rotation.z};
        const float scale[3] = {options.scale.x, options.scale.y, options.scale.z};
        float matrix[16];
        ImGuizmo::RecomposeMatrixFromComponents(translation, rotation, scale, matrix);

        ImGuizmo::SetDrawlist(ImGui::GetWindowDrawList());
        ImGuizmo::SetRect(viewportPos.x, viewportPos.y, viewportSize.x, viewportSize.y);

        if (ImGuizmo::Manipulate(&view.m[0][0], &projection.m[0][0], gizmoState.operation, gizmoState.mode, matrix))
        {
            float editedTranslation[3], editedRotation[3], editedScale[3];
            ImGuizmo::DecomposeMatrixToComponents(matrix, editedTranslation, editedRotation, editedScale);
            options.translation = Vector3(editedTranslation[0], editedTranslation[1], editedTranslation[2]);
            options.rotation = Vector3(editedRotation[0], editedRotation[1], editedRotation[2]);
            options.scale = Vector3(editedScale[0], editedScale[1], editedScale[2]);
        }
    }

    void updateHardwareInfo()
    {
        IDXGIAdapter4* dxgiAdapter = app->getDX12Module()->getAdapter();
        DXGI_ADAPTER_DESC1 adapterDesc = {};
        dxgiAdapter->GetDesc1(&adapterDesc);

        wcsncpy(gHardwareInfo.gpuName, adapterDesc.Description, 127);
        gHardwareInfo.gpuName[127] = L'\0';
        gHardwareInfo.dedicatedVideoMemory = adapterDesc.DedicatedVideoMemory;

        SYSTEM_INFO systemInfo = {};
        GetSystemInfo(&systemInfo);
        gHardwareInfo.processorCount = systemInfo.dwNumberOfProcessors;

        MEMORYSTATUSEX memoryStatusEx = {};
        memoryStatusEx.dwLength = sizeof(memoryStatusEx);
        if (GlobalMemoryStatusEx(&memoryStatusEx))
        {
            gHardwareInfo.totalPhysicalMemory = memoryStatusEx.ullTotalPhys;
        }
    }

    void hardwareInfoWindow()
    {
        // The window is submitted every frame while gShowHardwareInfo is true,
        // and never from inside a menu (see MainMenuUI).
        if (!ImGui::Begin("Hardware Info", &showHardwareInfo))
        {
            ImGui::End();
            return;
        }

        // GPU
        char gpuName[256];
        WideCharToMultiByte(CP_UTF8, 0, gHardwareInfo.gpuName, -1, gpuName, (int)sizeof(gpuName), nullptr, FALSE);
        ImGui::Text("GPU: %s", gpuName);

        int gpuMemoryMB = gHardwareInfo.dedicatedVideoMemory >> 20;
        ImGui::Text("VRAM: %d MB", gpuMemoryMB);

        // CPU
        int processorCount = static_cast<int>(gHardwareInfo.processorCount);
        ImGui::Text("CPU: %d logical processors", processorCount);

        // RAM
        int ramMB = gHardwareInfo.totalPhysicalMemory >> 20;
        ImGui::Text("RAM: %d MB", ramMB);

        ImGui::End();
    }


    void SceneUI(ModuleUI::SceneOptions& options)
    {
        ModuleScenes* sceneModule = app->getSceneModule();
        if (!sceneModule)
            return;

        const auto& names = sceneModule->getAvailableSceneNames();
        if (names.empty())
            return;

        ImGui::SetNextWindowSize(ImVec2(960.0f, 540.0f), ImGuiCond_FirstUseEver);
        if (!ImGui::Begin("Scene", &showSceneWindow))
        {
            ImGui::End();
            return;
        }

        const std::string& activeName = sceneModule->getActiveSceneName();
        if (ImGui::BeginCombo("Active Scene", activeName.empty() ? "<none>" : activeName.c_str()))
        {
            for (const auto& name : names)
            {
                if (ImGui::Selectable(name.c_str(), name == activeName))
                    sceneModule->requestLoadScene(name);
            }
            ImGui::EndCombo();
        }

        //todo: future improvement add better visual indicator
        if (sceneModule->isLoading())
            ImGui::Text("Loading scene '%s'...", sceneModule->getLoadingSceneName().c_str());

        const ImVec2 avail = ImGui::GetContentRegionAvail();
        if (avail.x >= 1.0f && avail.y >= 1.0f)
        {
            sceneModule->requestSceneSize(static_cast<UINT>(avail.x), static_cast<UINT>(avail.y));

            if (Scene* scene = sceneModule->getActiveScene())
            {
                if (RenderTarget* target = scene->getRenderTarget())
                {
                    if (target->isValid() && target->getTextureID() != 0)
                    {
                        ImGui::Image(target->getTextureID(), avail);

                        if ((options.flags & ModuleUI::SCENE_SHOW_GIZMO) && app->getCamera())
                        {
                            const ImVec2 imageMin = ImGui::GetItemRectMin();
                            const ImVec2 imageSize = ImGui::GetItemRectSize();
                            const Matrix view = app->getCamera()->getViewMatrix();
                            const Matrix projection = Matrix::CreatePerspectiveFieldOfView(
                                app->getCamera()->getFov(), target->getAspectRatio(),
                                app->getCamera()->getNearPlane(), app->getCamera()->getFarPlane());
                            EditTransform(options, imageMin, imageSize, view, projection);
                        }
                    }
                }
            }
        }

        ImGui::End();
    }


    void restoreDefaultLayout()
    {
        restoreLayout = false;
        //todo impl
    };

    void MainMenuUI()
    {
        if (ImGui::BeginMainMenuBar())
        {
            if (ImGui::BeginMenu("Widgets"))
            {
                ImGui::MenuItem("Scene", nullptr, &showSceneWindow);
                ImGui::MenuItem("Geometry Viewer Options", nullptr, &showSceneOpt);
                ImGui::MenuItem("Hardware Info", nullptr, &showHardwareInfo);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Action"))
            {
                ImGui::MenuItem("Restore default layout", nullptr, &restoreLayout);
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Help"))
            {
                ImGui::MenuItem("About", nullptr, &showAbout);
                ImGui::EndMenu();
            }
            ImGui::EndMainMenuBar();
        }

        // Submit windows here, outside the menu and once per frame,
        // to avoid problems with the Begin()/End() pairs.
        if (showHardwareInfo)
            hardwareInfoWindow();
        if (showAbout)
        {
            ImGui::Begin("About", &showAbout);
            ImGui::TextWrapped("About this Engine:");
            ImGui::Indent();
            ImGui::Text("* EngineDX");
            ImGui::Text("* engine to learn dx12");
            ImGui::Text("* Made by: Sergi AN");
            ImGui::Unindent();
            ImGui::End();
        }
        if (restoreLayout)
        {
            restoreDefaultLayout();
        }
    }
}

bool ModuleUI::init()
{
    updateHardwareInfo();
    //default options hardcoded, maybe read for the imgui .ini instead
    sceneOptions = {
        .flags = SCENE_SHOW_AXIS | SCENE_SHOW_GRID | SCENE_SHOW_GIZMO,
        .translation = Vector3::Zero,
        .rotation = Vector3::Zero,
        .scale = Vector3::One,
        .lightDirection = Vector3(-0.5f, -0.5f, -0.5f),
        .normalizeLightDirection = false,
        .lightColor = Color(1.0f, 1.0f, 1.0f),
        .ambientLightColor = Color(1.0f, 1.0f, 1.0f),
        .materialDiffuseColor = Color(1.0f, 1.0f, 1.0f),
        .materialSpecularColor = Color(0.0f, 0.0f, 0.0f),
        .shininess = 64.0f,
    };
    return true;
}

Matrix ModuleUI::getSceneTransform() const
{
    const float translation[3] = {sceneOptions.translation.x, sceneOptions.translation.y, sceneOptions.translation.z};
    const float rotation[3] = {sceneOptions.rotation.x, sceneOptions.rotation.y, sceneOptions.rotation.z};
    const float scale[3] = {sceneOptions.scale.x, sceneOptions.scale.y, sceneOptions.scale.z};
    Matrix transform;
    ImGuizmo::RecomposeMatrixFromComponents(translation, rotation, scale, &transform.m[0][0]);
    return transform;
}


void DockingUI()
{
    //todo impl
}


void ModuleUI::SceneOptionsUI()
{
    ImGui::SetNextWindowSize(ImVec2(540.0f, 700.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Geometry Viewer Options", &showSceneOpt))
    {
        ImGui::End();
        return;
    }

    ImGui::Text("FPS: [%.0f], Avg. elapsed (Ms): [%g]",
                (app->getFPS()), (app->getAvgElapsedMs()));
    ImGui::Separator();

    ImGui::CheckboxFlags("Show grid", &sceneOptions.flags, SCENE_SHOW_GRID);
    ImGui::CheckboxFlags("Show axis", &sceneOptions.flags, SCENE_SHOW_AXIS);
    ImGui::CheckboxFlags("Show guizmo", &sceneOptions.flags, SCENE_SHOW_GIZMO);

    ModuleScenes* sceneModule = app->getSceneModule();
    Scene* scene = sceneModule->getActiveScene();
    if (scene)
    {
        const std::vector<Model*> models = scene->getModels();
        Model* firstModel = !models.empty() ? models.front() : nullptr;
        if (firstModel)
        {
            const std::string name = firstModel->getName();
            ImGui::TextWrapped("Model loaded %s", name.empty() ? "<unnamed>" : name.c_str());
        }
        else
        {
            ImGui::TextDisabled("Model loaded: none");
        }

        const std::string& sceneName = sceneModule->getActiveSceneName();
        ImGui::Text("Scene %s with %zu objects and %zu models",
                    sceneName.empty() ? "<none>" : sceneName.c_str(),
                    scene->getLights().size() + models.size(), models.size());
    }
    else
    {
        ImGui::TextDisabled("No active scene loaded");
    }

    ImGui::Separator();

    if (!ImGui::GetIO().WantTextInput)
    {
        if (ImGui::IsKeyPressed(ImGuiKey_T))
            gizmoState.operation = ImGuizmo::TRANSLATE;
        if (ImGui::IsKeyPressed(ImGuiKey_E))
            gizmoState.operation = ImGuizmo::ROTATE;
        if (ImGui::IsKeyPressed(ImGuiKey_R))
            gizmoState.operation = ImGuizmo::SCALE;
    }

    if (ImGui::RadioButton("Translate", gizmoState.operation == ImGuizmo::TRANSLATE))
        gizmoState.operation = ImGuizmo::TRANSLATE;
    ImGui::SameLine();
    if (ImGui::RadioButton("Rotate", gizmoState.operation == ImGuizmo::ROTATE))
        gizmoState.operation = ImGuizmo::ROTATE;
    ImGui::SameLine();
    if (ImGui::RadioButton("Scale", gizmoState.operation == ImGuizmo::SCALE))
        gizmoState.operation = ImGuizmo::SCALE;

    constexpr ImGuiColorEditFlags kColorEditFlags =
        ImGuiColorEditFlags_DisplayRGB | ImGuiColorEditFlags_Uint8;

    ImGui::InputFloat3("Tr", &sceneOptions.translation.x);
    ImGui::InputFloat3("Rt", &sceneOptions.rotation.x);
    ImGui::InputFloat3("Sc", &sceneOptions.scale.x);

    if (ImGui::CollapsingHeader("Light", ImGuiTreeNodeFlags_DefaultOpen))
    {
        bool changed = ImGui::InputFloat3("Light Direction", &sceneOptions.lightDirection.x);
        ImGui::SameLine();
        if (ImGui::Checkbox("Normalize", &sceneOptions.normalizeLightDirection))
            changed = true;
        if (changed && sceneOptions.normalizeLightDirection &&
            sceneOptions.lightDirection.LengthSquared() > 1e-8f)
        {
            sceneOptions.lightDirection.Normalize();
        }

        ImGui::ColorEdit3("Light Colour", &sceneOptions.lightColor.x, kColorEditFlags);
        ImGui::ColorEdit3("Ambient Colour", &sceneOptions.ambientLightColor.x, kColorEditFlags);
    }

    if (ImGui::CollapsingHeader("Material", ImGuiTreeNodeFlags_DefaultOpen))
    {
        ImGui::ColorEdit3("Diffuse Colour", &sceneOptions.materialDiffuseColor.x, kColorEditFlags);
        ImGui::CheckboxFlags("Use Texture", &sceneOptions.flags, SCENE_MATERIAL_USE_TEXTURE);
        ImGui::ColorEdit3("Specular Colour", &sceneOptions.materialSpecularColor.x, kColorEditFlags);
        ImGui::InputFloat("shininess", &sceneOptions.shininess, 0.0f, 0.0f, "%.3f");
    }

    ImGui::End();
}


void ModuleUI::startUIComponents()
{
    // Allow dragging ImGui windows only from their title bar, so clicking on the
    // scene view (and its gizmo) doesn't start moving the window instead.
    ImGui::GetIO().ConfigWindowsMoveFromTitleBarOnly = true;
    ImGuizmo::BeginFrame();
    MainMenuUI();
    DockingUI();
    if (showSceneOpt)
        SceneOptionsUI();

    if (showSceneWindow)
        SceneUI(sceneOptions);

    if (ModuleScenes* sceneModule = app->getSceneModule())
    {
        if (Scene* scene = sceneModule->getActiveScene())
            scene->drawUI();
    }
}
