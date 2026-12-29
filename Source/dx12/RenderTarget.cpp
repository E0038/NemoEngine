#include "Globals.h"
#include "RenderTarget.h"

#include "Application.h"
#include "dx12/ModuleD3D12.h"
#include "dx12/ModuleResources.h"
#include "dx12/ModuleTargetDescriptors.h"
#include "imgui/ImGuiPass.h"

bool RenderTarget::create(ID3D12Device5* device, ImGuiPass* imGuiPass, UINT width, UINT height)
{
    assert(device != nullptr);
    assert(imGuiPass != nullptr);

    if (width == 0 || height == 0)
        return false;

    if (isValid() && this->width == width && this->height == height)
        return true;

    releaseResources();

    if (!createResources(device, width, height))
    {
        releaseResources();
        return false;
    }

    slotHandle = imGuiPass->allocTextureSlot();
    if (!slotHandle)
    {
        releaseResources();
        return false;
    }

    imGuiPass->updateTextureSRV(slotHandle, color.Get(), DXGI_FORMAT_R8G8B8A8_UNORM);
    gpuSrv = imGuiPass->getTextureSRV(slotHandle);
    this->width = width;
    this->height = height;
    return true;
}

void RenderTarget::destroy()
{
    releaseResources();
}

void RenderTarget::begin(ID3D12GraphicsCommandList* commandList) const
{
    if (!isValid())
        return;

    CD3DX12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        color.Get(),
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
        D3D12_RESOURCE_STATE_RENDER_TARGET);
    commandList->ResourceBarrier(1, &barrier);
}

void RenderTarget::end(ID3D12GraphicsCommandList* commandList) const
{
    if (!isValid())
        return;

    CD3DX12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        color.Get(),
        D3D12_RESOURCE_STATE_RENDER_TARGET,
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    commandList->ResourceBarrier(1, &barrier);
}

D3D12_CPU_DESCRIPTOR_HANDLE RenderTarget::getRTV() const
{
    assert(rtvHandle != 0);
    return app->getTargetDescriptors()->getRTVCPUHandle(rtvHandle);
}

D3D12_CPU_DESCRIPTOR_HANDLE RenderTarget::getDSV() const
{
    assert(dsvHandle != 0);
    return app->getTargetDescriptors()->getDSVCPUHandle(dsvHandle);
}

bool RenderTarget::createResources(ID3D12Device5* device, UINT w, UINT h)
{
    ModuleTargetDescriptors* targets = app->getTargetDescriptors();
    if (!targets)
        return false;

    CD3DX12_HEAP_PROPERTIES heapProperties(D3D12_HEAP_TYPE_DEFAULT);

    // Color
    CD3DX12_RESOURCE_DESC colorDesc = CD3DX12_RESOURCE_DESC::Tex2D(
        DXGI_FORMAT_R8G8B8A8_UNORM, w, h, 1, 1, 1, 0, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET);

    D3D12_CLEAR_VALUE colorClearValue = {};
    colorClearValue.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    colorClearValue.Color[0] = 0.2f;
    colorClearValue.Color[1] = 0.2f;
    colorClearValue.Color[2] = 0.2f;
    colorClearValue.Color[3] = 1.0f;

    HRESULT hr = device->CreateCommittedResource(
        &heapProperties,
        D3D12_HEAP_FLAG_NONE,
        &colorDesc,
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
        &colorClearValue,
        IID_PPV_ARGS(&color));
    if (FAILED(hr))
        return false;
    color->SetName(L"Scene Color Target");

    rtvHandle = targets->createRenderTargetView(color.Get());
    if (!rtvHandle)
        return false;

    // Depth
    CD3DX12_RESOURCE_DESC depthDesc = CD3DX12_RESOURCE_DESC::Tex2D(
        DXGI_FORMAT_D32_FLOAT, w, h, 1, 1, 1, 0, D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL);

    D3D12_CLEAR_VALUE depthClearValue = {};
    depthClearValue.Format = DXGI_FORMAT_D32_FLOAT;
    depthClearValue.DepthStencil.Depth = 1.0f;
    depthClearValue.DepthStencil.Stencil = 0;

    hr = device->CreateCommittedResource(
        &heapProperties,
        D3D12_HEAP_FLAG_NONE,
        &depthDesc,
        D3D12_RESOURCE_STATE_DEPTH_WRITE,
        &depthClearValue,
        IID_PPV_ARGS(&depth));
    if (FAILED(hr))
        return false;
    depth->SetName(L"Scene Depth Buffer");

    dsvHandle = targets->createDepthStencilView(depth.Get());
    if (!dsvHandle)
        return false;

    return true;
}

void RenderTarget::releaseResources()
{
    ModuleD3D12* d3d12 = app ? app->getDX12Module() : nullptr;
    ModuleResources* resources = app ? app->getResources() : nullptr;
    ModuleTargetDescriptors* targets = app ? app->getTargetDescriptors() : nullptr;
    ImGuiPass* imGuiPass = d3d12 ? d3d12->getImGUI() : nullptr;

    // RTV/DSV descriptors live in CPU-only heaps and can be freed immediately.
    if (targets)
    {
        if (rtvHandle)
            targets->releaseRTV(rtvHandle);
        if (dsvHandle)
            targets->releaseDSV(dsvHandle);
    }
    rtvHandle = 0;
    dsvHandle = 0;

    // Shader-visible SRV slot must stay valid until the GPU finishes the frame.
    if (slotHandle && imGuiPass)
        imGuiPass->releaseTextureSlot(slotHandle);
    slotHandle = 0;

    // Defer releasing the textures until the GPU has finished using them.
    if (color || depth)
    {
        const uint64_t frameNumber = d3d12 ? d3d12->getFrameIdx() : 0;
        if (resources)
        {
            if (color)
                resources->deferRelease(std::move(color), frameNumber);
            if (depth)
                resources->deferRelease(std::move(depth), frameNumber);
        }
        else
        {
            color.Reset();
            depth.Reset();
        }
    }

    gpuSrv = {};
    width = 0;
    height = 0;
}
