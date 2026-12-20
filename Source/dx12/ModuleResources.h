#pragma once
#include <filesystem>
#include <vector>

#include "DirectXTex.h"
#include "Globals.h"
#include "Module.h"

class ModuleResources : public Module
{
public:
    bool init() override;
    void preRender() override;
    bool cleanUp() override;
    /**
     * create an upload buffer
     * @param data the data to upload
     * @param size size of the data
     * @param name debug name
     * @return
     */
    ComPtr<ID3D12Resource> createUploadBuffer(const void* data, size_t size = 0, const char* name = nullptr) const;
    /**
     * creates an empty upload buffer
     * @param size
     * @param name debug name
     * @return
     */
    ComPtr<ID3D12Resource> createEmptyUploadBuffer(size_t size, const char* name = nullptr) const;
    ComPtr<ID3D12Resource> createDefaultBuffer(const void* data, size_t size = 0, const char* name = nullptr) const;
    ComPtr<ID3D12Resource> createEmptyDefaultBuffer(size_t size, const char* name = nullptr) const;
    // ComPtr<ID3D12Resource> createTexture(const void* data,size_t size=0, const char* name=nullptr);
    /**
     * loads a texture from a file
     * @param fp File path
     * @param name debug name
     * @return
     */
    ComPtr<ID3D12Resource> loadTexture(const std::filesystem::path& fp, const char* name = nullptr) const;
    /**
     * creates a texture from a loaded image
     * @param img a loaded image
     * @param name debug name
     * @return
     */
    ComPtr<ID3D12Resource> createTextureFromImage(const ScratchImage& img, const char* name = nullptr) const;
    /**
     * loads an image from a file
     * @param fp File path
     * @return
     */
    [[nodiscard]] ScratchImage loadImage(const std::filesystem::path& fp) const;

    /**
     * Queues a GPU resource to be released once the GPU has finished the frame
     * it was last used in.
     */
    void deferRelease(ComPtr<ID3D12Resource> resource, uint64_t frameNumber);
    /**
     * Releases all queued resources whose frame is complete.
     */
    void collectGarbage(uint64_t lastCompletedFrame);

    bool allocVertexBuffer(UINT numVertices, UINT strideInBytes, const void* initData, D3D12_VERTEX_BUFFER_VIEW& view);
    bool allocIndexBuffer(UINT numIndices, UINT strideInBytes, const void* initData, D3D12_INDEX_BUFFER_VIEW& view);
    // bool allocConstantBuffer(UINT size, const void* initData, D3D12_CONSTANT_BUFFER_VIEW_DESC& viewDesc);

private:
    struct DeferredRelease
    {
        ComPtr<ID3D12Resource> resource;
        uint64_t frameNumber = 0;
    };

    std::vector<DeferredRelease> deferredReleases;

    // GPU buffers created through allocVertexBuffer/allocIndexBuffer. They are
    // owned here so that the views returned to the meshes stay valid for the
    // whole lifetime of the module.
    std::vector<ComPtr<ID3D12Resource>> allocatedBuffers;

    ComPtr<ID3D12GraphicsCommandList4> commandList;
    ComPtr<ID3D12CommandAllocator> commandAllocator;
};
