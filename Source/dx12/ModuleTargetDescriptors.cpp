#include "Globals.h"
#include "ModuleTargetDescriptors.h"

#include "Application.h"
#include "dx12/ModuleD3D12.h"

ModuleTargetDescriptors::ModuleTargetDescriptors() = default;
ModuleTargetDescriptors::~ModuleTargetDescriptors() = default;

bool ModuleTargetDescriptors::init()
{
    ID3D12Device5* device = app->getDX12Module()->getDevice();
    if (!device)
        return false;

    D3D12_DESCRIPTOR_HEAP_DESC heapDesc = {};
    heapDesc.NumDescriptors = MAX_NUM_TARGETS;
    heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    if (FAILED(device->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&heapRT))))
        return false;
    heapRT->SetName(L"Target RTV Descriptor Heap");
    cpuStartRT = heapRT->GetCPUDescriptorHandleForHeapStart();
    rtDescriptorSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

    heapDesc.NumDescriptors = MAX_NUM_DEPTHS;
    heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
    if (FAILED(device->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&heapDS))))
        return false;
    heapDS->SetName(L"Target DSV Descriptor Heap");
    cpuStartDS = heapDS->GetCPUDescriptorHandleForHeapStart();
    dsDescriptorSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);

    return true;
}

UINT ModuleTargetDescriptors::createRTV(ID3D12Resource* resource)
{
    if (!heapRT || !resource)
        return 0;

    const UINT handle = rtHandles.allocHandle();
    if (!handle)
        return 0;

    app->getDX12Module()->getDevice()->CreateRenderTargetView(resource, nullptr, getRTVCPUHandle(handle));
    return handle;
}

UINT ModuleTargetDescriptors::createRTV(ID3D12Resource* resource, uint32_t arraySlice, uint32_t mipSlice,
                                        DXGI_FORMAT format)
{
    if (!heapRT || !resource)
        return 0;

    const UINT handle = rtHandles.allocHandle();
    if (!handle)
        return 0;

    const D3D12_RESOURCE_DESC resourceDesc = resource->GetDesc();
    D3D12_RENDER_TARGET_VIEW_DESC viewDesc = {};
    viewDesc.Format = format;
    if (resourceDesc.DepthOrArraySize > 1)
    {
        viewDesc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2DARRAY;
        viewDesc.Texture2DArray.MipSlice = mipSlice;
        viewDesc.Texture2DArray.FirstArraySlice = arraySlice;
        viewDesc.Texture2DArray.ArraySize = 1;
        viewDesc.Texture2DArray.PlaneSlice = 0;
    }
    else
    {
        viewDesc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
        viewDesc.Texture2D.MipSlice = mipSlice;
        viewDesc.Texture2D.PlaneSlice = 0;
    }

    app->getDX12Module()->getDevice()->CreateRenderTargetView(resource, &viewDesc, getRTVCPUHandle(handle));
    return handle;
}

UINT ModuleTargetDescriptors::createDSV(ID3D12Resource* resource)
{
    if (!heapDS || !resource)
        return 0;

    const UINT handle = dsHandles.allocHandle();
    if (!handle)
        return 0;

    app->getDX12Module()->getDevice()->CreateDepthStencilView(resource, nullptr, getDSVCPUHandle(handle));
    return handle;
}

void ModuleTargetDescriptors::releaseRTV(UINT handle)
{
    if (handle && rtHandles.validHandle(handle))
        rtHandles.freeHandle(handle);
}

void ModuleTargetDescriptors::releaseDSV(UINT handle)
{
    if (handle && dsHandles.validHandle(handle))
        dsHandles.freeHandle(handle);
}
