#include "Globals.h"
#include "Application.h"
#include "ModuleD3D12.h"
#include "ModuleCamera.h"
#include "debug/DebugDrawPass.h"

bool ModuleD3D12::init()
{
    bool ck = true;
    ComPtr<ID3D12Debug> debugInterface;
#ifdef _DEBUG
    ck = SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debugInterface)));
    if (ck)
        debugInterface->EnableDebugLayer();
#endif
    setWindowSize();
    ck = createDevice();
#ifdef _DEBUG
    ck = ck && enableDebug();
#endif
    ck = ck && createDrawCommandQueue();
    //moved here instead the Exercise so it's shared between scenes
    debugDrawPass = std::make_unique<DebugDrawPass>(device.Get(), drawCommandQueue.Get());
    ck = ck && createSwapChain();
    ck = ck && createRenderTargets();
    ck = ck && createDepthStencil();
    ck = ck && createCommandAllocator();
    ck = ck && createDrawFence();

    if (ck)
    {
        currentBackBufferIdx = swapChain->GetCurrentBackBufferIndex();
    }
    imGui = new ImGuiPass(device.Get(), hWnd, getRenderTargetDescriptor(), {0});

    return ck;
}

void ModuleD3D12::preRender()
{
    currentBackBufferIdx = swapChain->GetCurrentBackBufferIndex();
    if (drawFenceValues[currentBackBufferIdx] != 0)
    {
        drawFence->SetEventOnCompletion(drawFenceValues[currentBackBufferIdx], drawEvent);
        WaitForSingleObject(drawEvent, INFINITE);
        lastCompletedFrame = std::max(frameValues[currentBackBufferIdx], lastCompletedFrame.load());
    }
    frameValues[currentBackBufferIdx] = ++currentFrameIndex;

    commandAllocators[currentBackBufferIdx]->Reset();
    imGui->startFrame();
}

void ModuleD3D12::postRender()
{
    // UINT syncInterval = vsync ? 1 : 0;
    // UINT presentFlags = (!vsync && allowTearing) ? DXGI_PRESENT_ALLOW_TEARING : 0;

    swapChain->Present(0, 0);
    drawFenceValues[currentBackBufferIdx] = ++drawFenceCounter;
    {
        std::lock_guard lock(gpuMutex);
        drawCommandQueue->Signal(drawFence.Get(), drawFenceValues[currentBackBufferIdx]);
    }
}

void ModuleD3D12::render()
{
    /*
    ID3D12GraphicsCommandList* commandList = getCommandList();

    commandList->Reset(getCommandAllocator(), nullptr);

    CD3DX12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        getBackBuffer(), D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
    commandList->ResourceBarrier(1, &barrier);

    // just red
    float clearColor[] = {1.0f, 0, 0, 1.0f};
    auto rt = getRenderTargetDescriptor();
    commandList->ClearRenderTargetView(rt, clearColor, 0, nullptr);
    commandList->OMSetRenderTargets(1, &rt, FALSE, nullptr);

    imGui->record(commandList);

    barrier = CD3DX12_RESOURCE_BARRIER::Transition(getBackBuffer(), D3D12_RESOURCE_STATE_RENDER_TARGET,
                                                   D3D12_RESOURCE_STATE_PRESENT);
    commandList->ResourceBarrier(1, &barrier);

    commandList->Close();
    ID3D12CommandList* commandLists[] = {commandList};
    getDrawCommandQueue()->ExecuteCommandLists(UINT(std::size(commandLists)), commandLists);
    */
}

bool ModuleD3D12::cleanUp()
{
    if (drawEvent) CloseHandle(drawEvent);
    drawEvent = nullptr;
    delete imGui;
    return true;
}

D3D12_CPU_DESCRIPTOR_HANDLE ModuleD3D12::getRenderTargetDescriptor() const
{
    return CD3DX12_CPU_DESCRIPTOR_HANDLE(renderTargetDescriptorHeap->GetCPUDescriptorHandleForHeapStart(),
                                         currentBackBufferIdx,
                                         device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV));
}

void ModuleD3D12::flush()
{
    // Never called from the loading thread: uploads are fence-tracked instead
    std::lock_guard lock(gpuMutex);
    drawCommandQueue->Signal(drawFence.Get(), ++drawFenceCounter);
    drawFence->SetEventOnCompletion(drawFenceCounter, drawEvent);
    WaitForSingleObject(drawEvent, INFINITE);
}

bool ModuleD3D12::enableDebug() const
{
    bool ok = true;

    ComPtr<ID3D12InfoQueue> pInfoQueue;
    ok = ok && SUCCEEDED(device.As(&pInfoQueue));
    if (ok)
    {
        pInfoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_CORRUPTION, TRUE);
        pInfoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_ERROR, TRUE);
        pInfoQueue->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_WARNING, TRUE);
    }
    return ok;
};

void ModuleD3D12::setWindowSize()
{
    RECT clientRect = {};
    GetClientRect(hWnd, &clientRect);

    this->wWidth = unsigned(clientRect.right - clientRect.left);
    this->wHeight = unsigned(clientRect.bottom - clientRect.top);
};

bool ModuleD3D12::createDevice()
{
    bool ck = true;
    UINT createFactoryFlags = 0;
#if defined(_DEBUG)
    createFactoryFlags = DXGI_CREATE_FACTORY_DEBUG;
#endif
    ck = ck && SUCCEEDED(CreateDXGIFactory2(createFactoryFlags, IID_PPV_ARGS(&factory)));

    ck = ck && SUCCEEDED(
        factory->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter)));
    ck = ck && SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&device)));
    return ck;
}

void ModuleD3D12::resize()
{
    auto currentW = wWidth;
    auto currentH = wHeight;
    RECT clientRect = {};
    GetClientRect(hWnd, &clientRect);

    auto newWidth = static_cast<unsigned>(clientRect.right - clientRect.left);
    auto newHeight = static_cast<unsigned>(clientRect.bottom - clientRect.top);
    if (newWidth > 0 && newHeight > 0 && (currentW != newWidth || currentH != newHeight))
    {
        this->wWidth = newWidth;
        this->wHeight = newHeight;
        flush();
        for (unsigned i = 0; i < FRAMES_IN_FLIGHT; ++i)
        {
            backBuffers[i].Reset();
            drawFenceValues[i] = 0;
        }
        depthStencilBuffer.Reset();

        DXGI_SWAP_CHAIN_DESC swapChainDesc = {};

        bool ok = SUCCEEDED(swapChain->GetDesc(&swapChainDesc));
        ok = ok && SUCCEEDED(
            swapChain->ResizeBuffers(FRAMES_IN_FLIGHT, wWidth, wHeight, swapChainDesc.BufferDesc.Format, swapChainDesc.
                Flags));

        ok = ok && createRenderTargets();
        ok = ok && createDepthStencil();

        if (app->getCamera() != nullptr)
        {
            app->getCamera()->onResize(wWidth, wHeight);
        }
    }


}

bool ModuleD3D12::createDrawCommandQueue()
{
    D3D12_COMMAND_QUEUE_DESC desc = {};
    desc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    desc.Priority = D3D12_COMMAND_QUEUE_PRIORITY_NORMAL;
    desc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;
    desc.NodeMask = 0;

    bool ok = SUCCEEDED(device->CreateCommandQueue(&desc, IID_PPV_ARGS(&drawCommandQueue)));
    return ok;
}

bool ModuleD3D12::createSwapChain()
{
    DXGI_SWAP_CHAIN_DESC1 swapChainDesc = {};
    swapChainDesc.Width = wWidth;
    swapChainDesc.Height = wHeight;
    swapChainDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    swapChainDesc.Stereo = FALSE;
    swapChainDesc.SampleDesc = {1, 0};
    swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    swapChainDesc.BufferCount = FRAMES_IN_FLIGHT;
    swapChainDesc.Scaling = DXGI_SCALING_STRETCH;
    swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    swapChainDesc.AlphaMode = DXGI_ALPHA_MODE_UNSPECIFIED;
    // It is recommended to always allow tearing if tearing support is available.
    swapChainDesc.Flags = allowTearing ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0;

    ComPtr<IDXGISwapChain1> swapChain1;
    bool ok = SUCCEEDED(
        factory->CreateSwapChainForHwnd(drawCommandQueue.Get(), hWnd, &swapChainDesc, nullptr, nullptr, &swapChain1));

    ok = ok && SUCCEEDED(swapChain1.As(&swapChain));

    // Disable the Alt+Enter fullscreen toggle feature. Switching to fullscreen
    // will be handled manually.
    ok = SUCCEEDED(factory->MakeWindowAssociation(hWnd, DXGI_MWA_NO_ALT_ENTER));

    return ok;
}


bool ModuleD3D12::createRenderTargets()
{
    D3D12_DESCRIPTOR_HEAP_DESC desc = {};
    desc.NumDescriptors = FRAMES_IN_FLIGHT;
    desc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;

    bool ok = SUCCEEDED(device->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&renderTargetDescriptorHeap)));

    if (ok)
    {
        UINT rtvDescriptorSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

        D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle(renderTargetDescriptorHeap->GetCPUDescriptorHandleForHeapStart());

        for (int i = 0; ok && i < FRAMES_IN_FLIGHT; ++i)
        {
            ok = SUCCEEDED(swapChain->GetBuffer(i, IID_PPV_ARGS(&backBuffers[i])));

            backBuffers[i]->SetName(L"BackBuffer");

            device->CreateRenderTargetView(backBuffers[i].Get(), nullptr, rtvHandle);


            rtvHandle.ptr += rtvDescriptorSize;
        }
    }

    return ok;
}

bool ModuleD3D12::createDepthStencil()
{
    D3D12_CLEAR_VALUE clearValue = {
        .Format = DXGI_FORMAT_D32_FLOAT,
        .DepthStencil = {.Depth = 1.0f, .Stencil = 0}
    };
    auto heapProps = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_DEFAULT);
    CD3DX12_RESOURCE_DESC desc = CD3DX12_RESOURCE_DESC::Tex2D(DXGI_FORMAT_D32_FLOAT,
                                                              wWidth, wHeight, 1, 0, 1, 0,
                                                              D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL);

    bool ok = SUCCEEDED(
        device->CreateCommittedResource(&heapProps,
            D3D12_HEAP_FLAG_NONE, &desc,D3D12_RESOURCE_STATE_DEPTH_WRITE,
            &clearValue,IID_PPV_ARGS(&depthStencilBuffer)));
    if (ok)
    {
        depthStencilBuffer->SetName(L"DepthStencilBuffer");
        D3D12_DESCRIPTOR_HEAP_DESC dsvHeapDesc = {
            .Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV,
            .NumDescriptors = 1,
            .Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE,
        };
        ok = SUCCEEDED(device->CreateDescriptorHeap(&dsvHeapDesc, IID_PPV_ARGS(&depthDescriptorHeap)));
        if (ok) depthDescriptorHeap->SetName(L"Depth/Stencil Heap");
    }
    if (ok)
    {
        device->CreateDepthStencilView(depthStencilBuffer.Get(), nullptr,
                                       depthDescriptorHeap->GetCPUDescriptorHandleForHeapStart());
    }

    return ok;
}

bool ModuleD3D12::createCommandAllocator()
{
    bool ok = true;

    for (unsigned i = 0; ok && i < FRAMES_IN_FLIGHT; ++i)
    {
        ok = SUCCEEDED(
            device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&commandAllocators[i])));
    }

    ok = ok && SUCCEEDED(
        device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, commandAllocators[0].Get(), nullptr, IID_PPV_ARGS(&
            commandList)));
    ok = ok && SUCCEEDED(commandList->Close());

    return ok;
}

bool ModuleD3D12::createDrawFence()
{
    bool ok = SUCCEEDED(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&drawFence)));

    if (ok)
    {
        drawEvent = CreateEvent(NULL, FALSE, FALSE, NULL);
        ok = drawEvent != NULL;
    }

    return ok;
}
