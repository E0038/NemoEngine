#pragma once
#include "Globals.h"
#include "dx12/util/DeferredFreeHandleManager.h"

class ImGuiPass
{
public:
    // Slot 0 is reserved for the font atlas. All other texture slots are
    // allocated from an internal free-list pool.
    static constexpr UINT FONT_TEXTURE_SLOT = 0;
    static constexpr UINT MAX_TEXTURES = 32;

    ImGuiPass(ID3D12Device2* device, HWND hWnd, D3D12_CPU_DESCRIPTOR_HANDLE cpuTextHandle = { 0 }, D3D12_GPU_DESCRIPTOR_HANDLE gpuTextHandle = { 0 });
    ~ImGuiPass();

    void startFrame();
    void record(ID3D12GraphicsCommandList* commandList) const;

    /**
     * Reserves a texture slot from the pool.
     * @return an opaque slot handle, or 0 if the pool is full
     */
    [[nodiscard]] UINT allocTextureSlot();
    /**
     * Releases a reserved slot once the GPU has finished the frame it was last
     * used in.
     */
    void releaseTextureSlot(UINT slotHandle);
    /**
     * Creates or updates the SRV of a reserved slot.
     */
    void updateTextureSRV(UINT slotHandle, ID3D12Resource* resource, DXGI_FORMAT format);
    /**
     * Returns the GPU handle that can be passed to ImGui::Image() as ImTextureID.
     */
    [[nodiscard]] D3D12_GPU_DESCRIPTOR_HANDLE getTextureSRV(UINT slotHandle) const;

private:
    typedef DeferredFreeHandleManager<MAX_TEXTURES> TextureSlotHandles;

    TextureSlotHandles slotHandles;

    ComPtr<ID3D12DescriptorHeap> heap;

    D3D12_CPU_DESCRIPTOR_HANDLE heapCpuStart = {};
    D3D12_GPU_DESCRIPTOR_HANDLE heapGpuStart = {};
    UINT descriptorSize = 0;
};
