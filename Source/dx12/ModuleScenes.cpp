#include "Globals.h"
#include "ModuleScenes.h"
#include "Application.h"
#include "dx12/ModuleD3D12.h"

bool ModuleScenes::init()
{
    // Load the first registered scene by default.
    if (!sceneNames.empty())
        return loadScene(sceneNames.front());
    return true;
}

void ModuleScenes::update()
{
    if (active)
        active->update();
}

void ModuleScenes::preRender()
{
    processFinishedLoad();
    processPendingSize();
}

void ModuleScenes::render()
{
    if (!active)
        return;

    ModuleD3D12* d3d12 = app->getDX12Module();
    if (!d3d12)
        return;

    ID3D12GraphicsCommandList* commandList = d3d12->getCommandList();
    commandList->Reset(d3d12->getCommandAllocator(), nullptr);
    BEGIN_EVENT(commandList, "Scene Render Start");
    // ---- Scene pass (renders into the scene's own offscreen target) ----
    active->render(commandList);

    END_EVENT(commandList);
    // ---- Back buffer pass: clear, then let ImGui draw the scene texture ----
    const LONG width = static_cast<LONG>(d3d12->getWindowWidth());
    const LONG height = static_cast<LONG>(d3d12->getWindowHeight());

    CD3DX12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        d3d12->getBackBuffer(), D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
    commandList->ResourceBarrier(1, &barrier);

    D3D12_VIEWPORT viewport{
        .TopLeftX = 0.0, .TopLeftY = 0.0,
        .Width = static_cast<float>(width), .Height = static_cast<float>(height),
        .MinDepth = 0.0, .MaxDepth = 1.0
    };
    D3D12_RECT scissor{.left = 0, .top = 0, .right = width, .bottom = height};

    float clearColor[] = {0.1f, 0.1f, 0.1f, 1.0f};
    D3D12_CPU_DESCRIPTOR_HANDLE rt = d3d12->getRenderTargetDescriptor();
    commandList->RSSetViewports(1, &viewport);
    commandList->RSSetScissorRects(1, &scissor);
    commandList->OMSetRenderTargets(1, &rt, false, nullptr);
    commandList->ClearRenderTargetView(rt, clearColor, 0, nullptr);

    d3d12->getImGUI()->record(commandList);

    barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        d3d12->getBackBuffer(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
    commandList->ResourceBarrier(1, &barrier);

    if (SUCCEEDED(commandList->Close()))
    {
        // Serialize with upload submissions from the loading thread.
        std::lock_guard lock(d3d12->getGpuMutex());
        ID3D12CommandList* commandLists[] = {commandList};
        d3d12->getDrawCommandQueue()->ExecuteCommandLists(UINT(std::size(commandLists)), commandLists);
    }
}

bool ModuleScenes::cleanUp()
{
    // Join the loading thread before any module it uses is torn down. The
    // loaded scene is discarded; unloadScene flushes the GPU before releasing
    // the active scene, which also makes the discarded scene safe to destroy
    // later with this module.
    if (loadFuture.valid())
        loadFuture.wait();
    loading = false;

    return unloadScene();
}

void ModuleScenes::registerScene(const std::string& name, std::function<std::unique_ptr<Scene>()> factory)
{
    if (name.empty() || !factory || factories.contains(name))
        return;

    sceneNames.push_back(name);
    factories.emplace(name, std::move(factory));
}

void ModuleScenes::requestLoadScene(const std::string& name)
{
    if (name == activeName || name == loadingName)
        return;

    if (loading)
    {
        pendingSceneName = name; // queued; last request wins
        return;
    }

    startAsyncLoad(name);
}

void ModuleScenes::requestSceneSize(UINT width, UINT height)
{
    pendingWidth = width;
    pendingHeight = height;
}

void ModuleScenes::processPendingSize()
{
    if (pendingWidth == 0 || pendingHeight == 0)
        return;

    const UINT width = pendingWidth;
    const UINT height = pendingHeight;
    pendingWidth = 0;
    pendingHeight = 0;

    if (active)
        active->ensureSize(width, height);
}

void ModuleScenes::startAsyncLoad(const std::string& name)
{
    const auto it = factories.find(name);
    if (it == factories.end())
        return;

    // Copy the factory: the worker must not touch the shared registry.
    auto factory = it->second;
    loadingName = name;
    loading = true;

    loadFuture = std::async(std::launch::async, [factory = std::move(factory)]() -> std::unique_ptr<Scene>
    {
        std::unique_ptr<Scene> scene;
        try
        {
            scene = factory();
            if (scene && !scene->init())
                scene.reset();
        }
        catch (...)
        {
            scene.reset();
        }

        return scene;
    });
}

void ModuleScenes::processFinishedLoad()
{
    if (!loading || loadFuture.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        return;

    std::unique_ptr<Scene> scene;
    try
    {
        scene = loadFuture.get();
    }
    catch (...)
    {
        scene.reset();
    }
    loading = false;

    if (scene)
    {
        // Commit on the main thread. The previous scene stayed active and
        // rendered during the whole load, so a failed load keeps it on screen.
        unloadScene();
        active = std::move(scene);
        activeName = loadingName;
        // Selection is reset on every scene switch to the scene's default.
        active->setSelectedModel(active->getDefaultSelectedModel());
    }
    else
    {
        LOG("Error loading scene '%s'", loadingName.c_str());
    }
    loadingName.clear();

    // Start the queued request, if any.
    if (!pendingSceneName.empty())
    {
        const std::string next = pendingSceneName;
        pendingSceneName.clear();
        startAsyncLoad(next);
    }
}

bool ModuleScenes::loadScene(const std::string& name)
{
    if (active && name == activeName)
        return true;

    const auto it = factories.find(name);
    if (it == factories.end())
        return false;

    unloadScene();

    std::unique_ptr<Scene> scene = it->second();
    if (!scene || !scene->init())
        return false;

    active = std::move(scene);
    activeName = name;
    active->setSelectedModel(active->getDefaultSelectedModel());
    return true;
}

bool ModuleScenes::unloadScene()
{
    if (!active)
        return true;

    // Clear the selection before the scene's models are destroyed.
    active->setSelectedModel(nullptr);

    // Make sure the GPU is done with the target before it is released.
    if (app && app->getDX12Module())
        app->getDX12Module()->flush();

    active->destroy();
    active.reset();
    activeName.clear();
    return true;
}
