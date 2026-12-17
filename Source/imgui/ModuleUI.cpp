#include "Globals.h"
#include "ModuleUI.h"
#include <dxgi1_6.h>
#include <string>
#include <vector>
#include "Application.h"
#include "../dx12/RenderTarget.h"
#include "core/Scene.h"
#include "dx12/ModuleD3D12.h"
#include "dx12/ModuleScenes.h"
#include "3rdParty/ImGuizmo/ImGuizmo.h"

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
    bool showHardwareInfo = false;
    bool showAbout = false;
    bool showSceneWindow = true;
    bool showGizmos = false;
    bool restoreLayout = false;

    enum GIZMO_OPERATION
    {
        TRANSLATE,
        ROTATE,
        SCALE
    };

    enum GIZMO_MODE
    {
        LOCAL,
        WORLD
    };

    void EditTransform(float* cameraView, float* cameraProjection, float* matrix)
    {
        static ImGuizmo::OPERATION mCurrentGizmoOperation(ImGuizmo::ROTATE);
        static ImGuizmo::MODE mCurrentGizmoMode(ImGuizmo::WORLD);
        if (ImGui::IsKeyPressed(ImGuiKey_T))
            mCurrentGizmoOperation = ImGuizmo::TRANSLATE;
        if (ImGui::IsKeyPressed(ImGuiKey_E))
            mCurrentGizmoOperation = ImGuizmo::ROTATE;
        if (ImGui::IsKeyPressed(ImGuiKey_R))
            mCurrentGizmoOperation = ImGuizmo::SCALE;
        if (ImGui::RadioButton("Translate", mCurrentGizmoOperation == ImGuizmo::TRANSLATE))
            mCurrentGizmoOperation = ImGuizmo::TRANSLATE;
        ImGui::SameLine();
        if (ImGui::RadioButton("Rotate", mCurrentGizmoOperation == ImGuizmo::ROTATE))
            mCurrentGizmoOperation = ImGuizmo::ROTATE;
        ImGui::SameLine();
        if (ImGui::RadioButton("Scale", mCurrentGizmoOperation == ImGuizmo::SCALE))
            mCurrentGizmoOperation = ImGuizmo::SCALE;
        float matrixTranslation[3], matrixRotation[3], matrixScale[3];
        ImGuizmo::DecomposeMatrixToComponents(matrix, matrixTranslation, matrixRotation, matrixScale);
        ImGui::InputFloat3("Tr", matrixTranslation);
        ImGui::InputFloat3("Rt", matrixRotation);
        ImGui::InputFloat3("Sc", matrixScale);
        ImGuizmo::RecomposeMatrixFromComponents(matrixTranslation, matrixRotation, matrixScale, matrix);

        if (mCurrentGizmoOperation != ImGuizmo::SCALE)
        {
            if (ImGui::RadioButton("Local", mCurrentGizmoMode == ImGuizmo::LOCAL))
                mCurrentGizmoMode = ImGuizmo::LOCAL;
            ImGui::SameLine();
            if (ImGui::RadioButton("World", mCurrentGizmoMode == ImGuizmo::WORLD))
                mCurrentGizmoMode = ImGuizmo::WORLD;
        }
        static bool useSnap(false);
        if (ImGui::IsKeyPressed(ImGuiKey_S))
            useSnap = !useSnap;
        ImGui::Checkbox("##useSnap", &useSnap);
        ImGui::SameLine();
        // vec_t snap;
        switch (mCurrentGizmoOperation)
        {
        case ImGuizmo::TRANSLATE:
            // snap = config.mSnapTranslation;
            // ImGui::InputFloat3("Snap", &snap.x);
            break;
        case ImGuizmo::ROTATE:
            // snap = config.mSnapRotation;
            // ImGui::InputFloat("Angle Snap", &snap.x);
            break;
        case ImGuizmo::SCALE:
            // snap = config.mSnapScale;
            // ImGui::InputFloat("Scale Snap", &snap.x);
            break;
        default:
            break;
        }
        ImGuiIO& io = ImGui::GetIO();
        ImGuizmo::SetRect(0, 0, io.DisplaySize.x, io.DisplaySize.y);
        ImGuizmo::Manipulate(cameraView, cameraProjection, mCurrentGizmoOperation,
                             mCurrentGizmoMode, matrix, NULL, NULL);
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


    void SceneUI()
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

        const ImVec2 avail = ImGui::GetContentRegionAvail();
        if (avail.x >= 1.0f && avail.y >= 1.0f)
        {
            sceneModule->requestSceneSize(static_cast<UINT>(avail.x), static_cast<UINT>(avail.y));

            if (Scene* scene = sceneModule->getActiveScene())
            {
                if (RenderTarget* target = scene->getRenderTarget())
                {
                    if (target->isValid() && target->getTextureID() != 0)
                        ImGui::Image(target->getTextureID(), avail);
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
    return true;
}


void DockingUI()
{
    //todo impl
}

void ModuleUI::startUIComponents()
{
    MainMenuUI();
    DockingUI();

    if (showSceneWindow)
        SceneUI();

    if (ModuleScenes* sceneModule = app->getSceneModule())
    {
        if (Scene* scene = sceneModule->getActiveScene())
            scene->drawUI();
    }
}
