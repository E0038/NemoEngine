#include "Globals.h"
#include "SceneRenderTarget.h"
#include "imgui/ImGuiPass.h"



bool SceneRenderTarget::create(ID3D12Device5* device, ImGuiPass* imGuiPass, UINT width, UINT height)
{
    assert(device != nullptr);
    assert(imGuiPass != nullptr);

    if (width == 0 || height == 0)
        return false;

    if (isValid() && this->width == width && this->height == height)
        return true;

    if (srvSlot == 0)
        srvSlot = imGuiPass->allocTextureSlot();

    releaseResources();

    if (!createResources(device, width, height))
        return false;

    imGuiPass->updateTextureSRV(srvSlot, color.Get(), DXGI_FORMAT_R8G8B8A8_UNORM);
    gpuSrv = imGuiPass->getTextureSRV(srvSlot);
    this->width = width;
    this->height = height;
    return true;
}

void SceneRenderTarget::begin(ID3D12GraphicsCommandList* commandList) const
{
    if (!isValid())
        return;

    CD3DX12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        color.Get(),
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
        D3D12_RESOURCE_STATE_RENDER_TARGET);
    commandList->ResourceBarrier(1, &barrier);
}

void SceneRenderTarget::end(ID3D12GraphicsCommandList* commandList) const
{
    if (!isValid())
        return;

    CD3DX12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        color.Get(),
        D3D12_RESOURCE_STATE_RENDER_TARGET,
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    commandList->ResourceBarrier(1, &barrier);
}

D3D12_CPU_DESCRIPTOR_HANDLE SceneRenderTarget::getRTV() const
{
    assert(rtvHeap != nullptr);
    return rtvHeap->GetCPUDescriptorHandleForHeapStart();
}

D3D12_CPU_DESCRIPTOR_HANDLE SceneRenderTarget::getDSV() const
{
    assert(dsvHeap != nullptr);
    return dsvHeap->GetCPUDescriptorHandleForHeapStart();
}

bool SceneRenderTarget::createResources(ID3D12Device5* device, UINT w, UINT h)
{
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

    D3D12_DESCRIPTOR_HEAP_DESC rtvHeapDesc = {};
    rtvHeapDesc.NumDescriptors = 1;
    rtvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    rtvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    if (FAILED(device->CreateDescriptorHeap(&rtvHeapDesc, IID_PPV_ARGS(&rtvHeap))))
        return false;
    rtvHeap->SetName(L"Scene RTV Heap");
    device->CreateRenderTargetView(color.Get(), nullptr, getRTV());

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

    D3D12_DESCRIPTOR_HEAP_DESC dsvHeapDesc = {};
    dsvHeapDesc.NumDescriptors = 1;
    dsvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
    dsvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    if (FAILED(device->CreateDescriptorHeap(&dsvHeapDesc, IID_PPV_ARGS(&dsvHeap))))
        return false;
    dsvHeap->SetName(L"Scene DSV Heap");
    device->CreateDepthStencilView(depth.Get(), nullptr, getDSV());

    return true;
}

void SceneRenderTarget::releaseResources()
{
    color.Reset();
    depth.Reset();
    rtvHeap.Reset();
    dsvHeap.Reset();
    gpuSrv = {};
    width = 0;
    height = 0;
}
