#pragma once

class ImGuiPass
{
public:
    // only need 2 for now one for the font and another one for the main scene texture, I leave a 3 to have one empty slot
    // once we have more scenes we can increase this number
    // I pref for now to leave it with a few empty slots and get and error if when we try to reserve more slots.
    //todo: move this this alloc logic to another module.
    static constexpr UINT MAX_TEXTURES = 3;

    ImGuiPass(ID3D12Device2* device, HWND hWnd, D3D12_CPU_DESCRIPTOR_HANDLE cpuTextHandle = { 0 }, D3D12_GPU_DESCRIPTOR_HANDLE gpuTextHandle = { 0 });
    ~ImGuiPass();

    static void startFrame();
    void record(ID3D12GraphicsCommandList* commandList) const;

    /**
     * Reserves a descriptor slot so a user texture can be sampled by ImGui::Image().
     * Slot 0 is reserved for the font atlas, so the first reserved slot is 1.
     * @return the reserved slot index
     */
    UINT allocTextureSlot();
    /**
     * Creates or updates the SRV of an already reserved slot.
     */
    void updateTextureSRV(UINT slot, ID3D12Resource* resource, DXGI_FORMAT format);
    /**
     * Returns the GPU handle that can be passed to ImGui::Image() as ImTextureID.
     */
    [[nodiscard]] D3D12_GPU_DESCRIPTOR_HANDLE getTextureSRV(UINT slot) const;

private:
    ComPtr<ID3D12DescriptorHeap> heap;

    D3D12_CPU_DESCRIPTOR_HANDLE heapCpuStart = {};
    D3D12_GPU_DESCRIPTOR_HANDLE heapGpuStart = {};
    UINT descriptorSize = 0;
    UINT nextTextureSlot = 1; // slot 0 is used by the font.
};
