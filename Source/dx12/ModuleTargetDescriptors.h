#pragma once
#include "Globals.h"
#include "Module.h"
#include "util/HandleManager.h"

class ModuleTargetDescriptors : public Module
{
public:
    ModuleTargetDescriptors() = default;

    bool init() override;

    /**
     * Allocates an RTV descriptor from the pool and creates the view.
     * @return the RTV handle, or 0 on failure
     */
    uint32_t createRenderTargetView(ID3D12Resource* resource);
    uint32_t createRenderTargetView(ID3D12Resource* resource, uint32_t arraySlice, uint32_t mipSlice, DXGI_FORMAT format);

    /**
     * Allocates a DSV descriptor from the pool and creates the view.
     * @return the DSV handle, or 0 on failure
     */
    uint32_t createDepthStencilView(ID3D12Resource* resource);

    /**
     * RTV/DSV descriptors live in CPU-only heaps; they are consumed when the
     * command list is recorded, so their slots can be reused immediately.
     */
    void releaseRTV(UINT handle);
    [[nodiscard]] D3D12_CPU_DESCRIPTOR_HANDLE getRTVCPUHandle(UINT handle) const
    {
        return CD3DX12_CPU_DESCRIPTOR_HANDLE(cpuStartRT, rtHandles.indexFromHandle(handle), rtDescriptorSize);
    }

    void releaseDSV(uint32_t handle);
    [[nodiscard]] D3D12_CPU_DESCRIPTOR_HANDLE getDSVCPUHandle(UINT handle) const
    {
        return CD3DX12_CPU_DESCRIPTOR_HANDLE(cpuStartDS, dsHandles.indexFromHandle(handle), dsDescriptorSize);
    }

    [[nodiscard]] bool isValidRTV(uint32_t handle) const { return rtHandles.validHandle(handle); }
    [[nodiscard]] bool isValidDSV(uint32_t handle) const { return dsHandles.validHandle(handle); }

private:
    enum { MAX_NUM_TARGETS = 256, MAX_NUM_DEPTHS = 128 };

    typedef HandleManager<MAX_NUM_TARGETS> RTVHandles;
    typedef HandleManager<MAX_NUM_DEPTHS> DSVHandles;

    ComPtr<ID3D12DescriptorHeap> heapRT;
    D3D12_CPU_DESCRIPTOR_HANDLE cpuStartRT = {0};
    UINT rtDescriptorSize = 0;

    ComPtr<ID3D12DescriptorHeap> heapDS;
    D3D12_CPU_DESCRIPTOR_HANDLE cpuStartDS = {0};
    UINT dsDescriptorSize = 0;

    RTVHandles rtHandles;
    DSVHandles dsHandles;
};
