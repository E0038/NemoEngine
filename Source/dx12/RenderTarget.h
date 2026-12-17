#pragma once
#include "Globals.h"

class ImGuiPass;

/**
 * GPU resources needed to render a Scene offscreen and display it inside an
 * ImGui window. A Scene owns one of these; only one scene is loaded at a time.
 * RTV/DSV descriptors are pooled in ModuleTargetDescriptors and the texture SRV
 * slot is pooled in ImGuiPass. Old resources and descriptor slots are released
 * through ModuleResources' deferred free queue, so resizing never has to flush
 * the GPU.
 */
class RenderTarget
{
public:
    // Avoids recreating (and releasing) for tiny size changes.
    static constexpr UINT RESIZE_THRESHOLD = 16;

    /**
     * Creates the color/depth resources and their views.
     */
    bool create(ID3D12Device5* device, ImGuiPass* imGuiPass, UINT width, UINT height);

    /**
     * Releases the target's resources, descriptors and ImGui texture slot.
     * GPU resources and shader-visible descriptors are deferred until the GPU
     * has finished the frame they were last used in.
     */
    void destroy();

    /**
     * Transitions the texture to RENDER_TARGET.
     */
    void begin(ID3D12GraphicsCommandList* commandList) const;
    /**
     * Transitions the texture back to PIXEL_SHADER_RESOURCE.
     */
    void end(ID3D12GraphicsCommandList* commandList) const;

    [[nodiscard]] D3D12_CPU_DESCRIPTOR_HANDLE getRTV() const;
    [[nodiscard]] D3D12_CPU_DESCRIPTOR_HANDLE getDSV() const;
    [[nodiscard]] ImTextureID getTextureID() const { return gpuSrv.ptr; }
    [[nodiscard]] UINT getWidth() const { return width; }
    [[nodiscard]] UINT getHeight() const { return height; }
    [[nodiscard]] float getAspectRatio() const
    {
        // prevent div by zero if the dimensions are not set.
        return height != 0 ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;
    }
    [[nodiscard]] bool isValid() const { return color != nullptr; }

private:
    bool createResources(ID3D12Device5* device, UINT w, UINT h);
    void releaseResources();

    ComPtr<ID3D12Resource> color;
    ComPtr<ID3D12Resource> depth;
    D3D12_GPU_DESCRIPTOR_HANDLE gpuSrv = {};
    UINT rtvHandle = 0;
    UINT dsvHandle = 0;
    UINT slotHandle = 0;
    UINT width = 0;
    UINT height = 0;
};
