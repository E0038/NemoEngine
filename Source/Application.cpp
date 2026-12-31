#include "Globals.h"
#include "Application.h"

#include "dx12/ModuleCamera.h"
#include "dx12/ModuleD3D12.h"
#include "dx12/ModuleResources.h"
#include "dx12/ModuleSampler.h"
#include "dx12/ModuleScenes.h"
#include "dx12/ModuleShaderDescriptors.h"
#include "dx12/ModuleTargetDescriptors.h"
#include "dx12/ModuleRingBuffer.h"

#include "imgui/ModuleUI.h"
#include "input/ModuleInput.h"

#include "scenes/Assignment1Scene.h"
#include "scenes/DuckScene.h"
#include "scenes/DuckWithLights.h"
#include "scenes/ModelViewerScene.h"

Application::Application(int argc, wchar_t** argv, void* hWnd) : tickList(), tickIndex(0)
{
    //register modules
    this->hWnd = static_cast<HWND>(hWnd);
    modules.push_back(new ModuleInput(static_cast<HWND>(hWnd)));
    modules.push_back(d3d12 = new ModuleD3D12(static_cast<HWND>(hWnd)));
    modules.push_back(ringBuffer = new ModuleRingBuffer(d3d12));
    modules.push_back(targetDescriptors = new ModuleTargetDescriptors());
    modules.push_back(resources = new ModuleResources());
    modules.push_back(shaderDescriptors = new ModuleShaderDescriptors());
    modules.push_back(camera = new ModuleCamera());
    modules.push_back(samplers = new ModuleSampler());
    modules.push_back(sceneModule = new ModuleScenes());
    modules.push_back(ui = new ModuleUI());

    //register Scene loaders
    sceneModule->registerScene("Duck Scene, Quack!", [] { return std::make_unique<DuckWithLights>(); });
    sceneModule->registerScene("Duck Scene,legacy without lights!", [] { return std::make_unique<DuckScene>(); });
    sceneModule->registerScene("Model Viewer", [] { return std::make_unique<ModelViewerScene>(); });
    sceneModule->registerScene("Assignment 1", [] { return std::make_unique<Assignment1Scene>(); });

}

Application::~Application()
{
    cleanUp();

    for (auto it = modules.rbegin(); it != modules.rend(); ++it)
    {
        delete *it;
    }
}

bool Application::init()
{
    bool ret = true;

    for (auto it = modules.begin(); it != modules.end() && ret; ++it)
        ret = (*it)->init();

    lastMilis = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch())
    .count();

    return ret;
}

void Application::update()
{
    using namespace std::chrono_literals;

    // Update milis
    uint64_t currentMilis = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();

    elapsedMilis = currentMilis - lastMilis;
    lastMilis = currentMilis;
    tickSum -= tickList[tickIndex];
    tickSum += elapsedMilis;
    tickList[tickIndex] = elapsedMilis;
    tickIndex = (tickIndex + 1) % MAX_FPS_TICKS;

    if (!app->paused)
    {
        for (auto it = modules.begin(); it != modules.end(); ++it)
            (*it)->update();

        for (auto it = modules.begin(); it != modules.end(); ++it)
            (*it)->preRender();

        for (auto it = modules.begin(); it != modules.end(); ++it)
            (*it)->render();

        for (auto it = modules.begin(); it != modules.end(); ++it)
            (*it)->postRender();
    }
}

bool Application::cleanUp()
{
    bool ret = true;

    for (auto it = modules.rbegin(); it != modules.rend() && ret; ++it)
        ret = (*it)->cleanUp();

    return ret;
}
