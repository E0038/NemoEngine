#include "Globals.h"
#include "ModuleUI.h"
#include <dxgi1_6.h>
#include <cmath>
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
    // copied from Imgui https://github.com/ocornut/imgui/issues/1901
    // there is also other inserting examples in the thread.
    bool Spinner(const char* label, float radius, int thickness, const ImU32& color) {
        ImGuiWindow* window = ImGui::GetCurrentWindow();
        if (window->SkipItems)
            return false;

        ImGuiContext& g = *GImGui;
        const ImGuiStyle& style = g.Style;
        const ImGuiID id = window->GetID(label);

        ImVec2 pos = window->DC.CursorPos;
        ImVec2 size((radius )*2, (radius + style.FramePadding.y)*2);

        const ImRect bb(pos, ImVec2(pos.x + size.x, pos.y + size.y));
        ImGui::ItemSize(bb, style.FramePadding.y);
        if (!ImGui::ItemAdd(bb, id))
            return false;

        // Render
        window->DrawList->PathClear();

        int num_segments = 30;
        int start = abs(ImSin(g.Time*1.8f)*(num_segments-5));

        const float a_min = IM_PI*2.0f * ((float)start) / (float)num_segments;
        const float a_max = IM_PI*2.0f * ((float)num_segments-3) / (float)num_segments;

        const ImVec2 centre = ImVec2(pos.x+radius, pos.y+radius+style.FramePadding.y);

        for (int i = 0; i < num_segments; i++) {
            const float a = a_min + ((float)i / (float)num_segments) * (a_max - a_min);
            window->DrawList->PathLineTo(ImVec2(centre.x + ImCos(a+g.Time*8) * radius,
                                                centre.y + ImSin(a+g.Time*8) * radius));
        }

        window->DrawList->PathStroke(color, false, thickness);
        return true;
    }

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
    bool sceneWindowFocused = false;
    bool restoreLayout = false;
    bool showSceneOpt = true;

    struct GizmoState
    {
        ImGuizmo::OPERATION operation = ImGuizmo::ROTATE;
        ImGuizmo::MODE mode = ImGuizmo::WORLD;
    };

    GizmoState gizmoState;

    void EditTransform(Model* model, const ImVec2& viewportPos, const ImVec2& viewportSize,
                       const Matrix& view, const Matrix& projection)
    {
        ImGuizmo::SetDrawlist(ImGui::GetWindowDrawList());
        ImGuizmo::SetRect(viewportPos.x, viewportPos.y, viewportSize.x, viewportSize.y);

        // Manipulate the selected model's transform matrix directly: no TRS
        // decomposition, so the edit is stored exactly as the gizmo leaves it.
        ImGuizmo::Manipulate(&view.m[0][0], &projection.m[0][0], gizmoState.operation, gizmoState.mode,
                             &model->getTransform().m[0][0]);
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
        sceneWindowFocused = ImGui::IsWindowFocused();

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
        {
            const std::string label = "Loading scene '" + sceneModule->getLoadingSceneName() + "'...";
            ModuleUI::DrawLoadingIndicator(label.c_str());
        }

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

                        // Double-click in the viewport selects the model under
                        // the cursor; double-clicking empty space clears it.
                        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) &&
                            app->getCamera() && !ImGuizmo::IsOver() && !ImGuizmo::IsUsing())
                        {
                            const ImVec2 imageMin = ImGui::GetItemRectMin();
                            const ImVec2 imageSize = ImGui::GetItemRectSize();
                            const ImVec2 mouse = ImGui::GetMousePos();
                            //todo: this is has to many inner if its a bit ugly maybe refactor in the future
                            if (imageSize.x > 0.0f && imageSize.y > 0.0f)
                            {
                                const Vector2 uv((mouse.x - imageMin.x) / imageSize.x,
                                                 (mouse.y - imageMin.y) / imageSize.y);
                                const Matrix view = app->getCamera()->getViewMatrix();
                                const Matrix projection = Matrix::CreatePerspectiveFieldOfView(
                                    app->getCamera()->getFov(), target->getAspectRatio(),
                                    app->getCamera()->getNearPlane(), app->getCamera()->getFarPlane());
                                scene->setSelectedModel(scene->pickModel(uv, view, projection));
                            }
                        }

                        if ((options.flags & ModuleUI::SCENE_SHOW_GIZMO) && app->getCamera())
                        {
                            if (Model* selected = scene->getModelSelected())
                            {
                                const ImVec2 imageMin = ImGui::GetItemRectMin();
                                const ImVec2 imageSize = ImGui::GetItemRectSize();
                                const Matrix view = app->getCamera()->getViewMatrix();
                                const Matrix projection = Matrix::CreatePerspectiveFieldOfView(
                                    app->getCamera()->getFov(), target->getAspectRatio(),
                                    app->getCamera()->getNearPlane(), app->getCamera()->getFarPlane());
                                EditTransform(selected, imageMin, imageSize, view, projection);
                            }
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

bool ModuleUI::isSceneWindowFocused() const
{
    return sceneWindowFocused;
}

void ModuleUI::DrawLoadingIndicator(const char* label)
{
    ImGui::Text(label);
    Spinner(label,15,2,ImGui::GetColorU32(ImGuiCol_Button));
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

    // Numeric transform of the selected model, kept in sync with the gizmo:
    // decompose its matrix, edit the components, recompose on change.
    if (ModuleScenes* sceneModule = app->getSceneModule())
    {
        if (Scene* scene = sceneModule->getActiveScene())
        {
            if (Model* model = scene->getModelSelected())
            {
                Matrix transform = model->getTransform();
                float translation[3], rotation[3], scale[3];
                ImGuizmo::DecomposeMatrixToComponents(&transform.m[0][0], translation, rotation, scale);

                bool changed = ImGui::InputFloat3("Tr", translation);
                changed |= ImGui::InputFloat3("Rt", rotation);
                changed |= ImGui::InputFloat3("Sc", scale);

                if (changed)
                {
                    Matrix recomposed;
                    ImGuizmo::RecomposeMatrixFromComponents(translation, rotation, scale, &recomposed.m[0][0]);
                    model->getTransform() = recomposed;
                }
            }
        }
    }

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

    sceneWindowFocused = false;
    if (showSceneWindow)
        SceneUI(sceneOptions);

    if (ModuleScenes* sceneModule = app->getSceneModule())
    {
        if (Scene* scene = sceneModule->getActiveScene())
            scene->drawUI();
    }
}
