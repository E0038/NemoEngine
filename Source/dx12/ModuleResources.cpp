#include "Globals.h"
#include "ModuleResources.h"

#include <cstdint>
#include <utility>

#include "Application.h"
#include "ModuleD3D12.h"
#include "DirectXTex.h"

bool ModuleResources::init()
{
    ModuleD3D12* d3d12 = app->getDX12Module();
    ID3D12Device4* device = d3d12->getDevice();

    // Uploads are tracked with this fence instead of flushing the GPU after
    // every texture/buffer upload, so loading never blocks on the GPU.
    return SUCCEEDED(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&uploadFence)));
}

void ModuleResources::preRender()
{
    ModuleD3D12* d3d12 = app->getDX12Module();
    if (!d3d12)
        return;

    std::lock_guard lock(d3d12->getGpuMutex());

    collectGarbage(d3d12->getLastCompletedFrame());

    // Release upload staging buffers and command lists once the GPU is done.
    const uint64_t completed = uploadFence ? uploadFence->GetCompletedValue() : 0;
    auto it = pendingUploads.begin();
    while (it != pendingUploads.end())
    {
        if (it->fenceValue <= completed)
            it = pendingUploads.erase(it);
        else
            ++it;
    }
}

bool ModuleResources::cleanUp()
{
    if (ModuleD3D12* d3d12 = app->getDX12Module())
        d3d12->flush();
    deferredReleases.clear();
    allocatedBuffers.clear();
    pendingUploads.clear();
    uploadFence.Reset();
    return true;
}

void ModuleResources::deferRelease(ComPtr<ID3D12Resource> resource, uint64_t frameNumber)
{
    if (!resource)
        return;
    deferredReleases.push_back({ std::move(resource), frameNumber });
}

void ModuleResources::collectGarbage(uint64_t lastCompletedFrame)
{
    auto it = deferredReleases.begin();
    while (it != deferredReleases.end())
    {
        if (it->frameNumber <= lastCompletedFrame)
            it = deferredReleases.erase(it);
        else
            ++it;
    }
}

bool ModuleResources::allocVertexBuffer(UINT numVertices, UINT strideInBytes, const void* initData,
                                        D3D12_VERTEX_BUFFER_VIEW& view)
{
    const size_t size = size_t(numVertices) * strideInBytes;

    if (numVertices == 0 || strideInBytes == 0 || initData == nullptr)
        return false;

    ComPtr<ID3D12Resource> buffer = createUploadBuffer(initData, size, "vertex_buffer");
    if (!buffer)
        return false;

    view.BufferLocation = buffer->GetGPUVirtualAddress();
    view.SizeInBytes = UINT(size);
    view.StrideInBytes = strideInBytes;

    // Keep the resource alive for as long as the module (and therefore the
    // view) exists.
    allocatedBuffers.emplace_back(std::move(buffer));

    return true;
}

bool ModuleResources::allocIndexBuffer(UINT numIndices, UINT strideInBytes, const void* initData,
                                       D3D12_INDEX_BUFFER_VIEW& view)
{
    const size_t size = size_t(numIndices) * strideInBytes;

    if (numIndices == 0 || initData == nullptr)
        return false;

    DXGI_FORMAT format;
    switch (strideInBytes)
    {
    case sizeof(uint16_t):
        format = DXGI_FORMAT_R16_UINT;
        break;
    case sizeof(uint32_t):
        format = DXGI_FORMAT_R32_UINT;
        break;
    default:
        return false;
    }

    ComPtr<ID3D12Resource> buffer = createUploadBuffer(initData, size, "index_buffer");
    if (!buffer)
        return false;

    view.BufferLocation = buffer->GetGPUVirtualAddress();
    view.SizeInBytes = UINT(size);
    view.Format = format;

    allocatedBuffers.emplace_back(std::move(buffer));

    return true;
}

ComPtr<ID3D12Resource> ModuleResources::createUploadBuffer(const void* data, size_t size, const char* name) const
{
    if (size == 0) size = sizeof(data);
    ComPtr<ID3D12Resource> buffer = createEmptyUploadBuffer(size, name);

    BYTE* pData = nullptr;
    CD3DX12_RANGE readRange(0, 0);
    buffer->Map(0, &readRange, reinterpret_cast<void**>(&pData));
    memcpy(pData, data, size);
    buffer->Unmap(0, nullptr);

    return buffer;
}


ComPtr<ID3D12Resource> ModuleResources::createDefaultBuffer(const void* data, size_t size, const char* name)
{
    if (size == 0) size = sizeof(data);

    auto defBuff = createEmptyDefaultBuffer(size, name);
    auto uploadBuff = createEmptyUploadBuffer(size, "tmp_upload_buff");

    BYTE* pData = nullptr;
    CD3DX12_RANGE readRange(0, 0);
    uploadBuff->Map(0, &readRange, reinterpret_cast<void**>(&pData));
    memcpy(pData, data, size);
    uploadBuff->Unmap(0, nullptr);

    ID3D12Device4* device = app->getDX12Module()->getDevice();
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList4> commandList;
    if (FAILED(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&allocator))) ||
        FAILED(device->CreateCommandList1(0, D3D12_COMMAND_LIST_TYPE_DIRECT, D3D12_COMMAND_LIST_FLAG_NONE,
                                          IID_PPV_ARGS(&commandList))) ||
        FAILED(commandList->Reset(allocator.Get(), nullptr)))
        return nullptr;

    commandList->CopyBufferRegion(defBuff.Get(), 0, uploadBuff.Get(), 0, size);
    if (FAILED(commandList->Close()))
        return nullptr;

    // No GPU wait: the copy is ordered before any later submission on the queue.
    submitAsyncUpload(std::move(allocator), std::move(commandList), std::move(uploadBuff));
    return defBuff;
}

void ModuleResources::submitAsyncUpload(ComPtr<ID3D12CommandAllocator> allocator,
                                        ComPtr<ID3D12GraphicsCommandList4> commandList,
                                        ComPtr<ID3D12Resource> stagingBuffer)
{
    ModuleD3D12* d3d12 = app->getDX12Module();
    std::lock_guard lock(d3d12->getGpuMutex());

    ID3D12CommandList* commandLists[] = {commandList.Get()};
    d3d12->getDrawCommandQueue()->ExecuteCommandLists(UINT(std::size(commandLists)), commandLists);

    const uint64_t fenceValue = ++uploadFenceValue;
    d3d12->getDrawCommandQueue()->Signal(uploadFence.Get(), fenceValue);

    // Keep everything the GPU still needs alive until the fence completes.
    pendingUploads.push_back(
        {std::move(allocator), std::move(commandList), std::move(stagingBuffer), fenceValue});
}

ComPtr<ID3D12Resource> ModuleResources::createEmptyUploadBuffer(const size_t size, const char* name) const
{
    ModuleD3D12* d3d12 = app->getDX12Module();
    ID3D12Device2* device = d3d12->getDevice();

    ComPtr<ID3D12Resource> buffer;

    auto heapProps = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_UPLOAD);
    CD3DX12_RESOURCE_DESC desc = CD3DX12_RESOURCE_DESC::Buffer(size);

    device->CreateCommittedResource(&heapProps, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                    IID_PPV_ARGS(&buffer));
    if (name)
    {
        std::wstring convertStr(name, name + strlen(name));
        buffer->SetName(convertStr.c_str());
    }
    return buffer;
}

ComPtr<ID3D12Resource> ModuleResources::createEmptyDefaultBuffer(const size_t size, const char* name) const
{
    ModuleD3D12* d3d12 = app->getDX12Module();
    ID3D12Device2* device = d3d12->getDevice();

    ComPtr<ID3D12Resource> buffer;

    auto heapProps = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_DEFAULT);
    CD3DX12_RESOURCE_DESC desc = CD3DX12_RESOURCE_DESC::Buffer(size);
    device->CreateCommittedResource(&heapProps, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COMMON, nullptr,
                                    IID_PPV_ARGS(&buffer));
    if (name)
    {
        std::wstring convertStr(name, name + strlen(name));
        buffer->SetName(convertStr.c_str());
    }

    return buffer;
}

ScratchImage ModuleResources::loadImage(const std::filesystem::path& fp) const
{
    auto path = fp.c_str();
    ScratchImage texture;
    bool ck = SUCCEEDED(LoadFromDDSFile(path, DDS_FLAGS_NONE, nullptr, texture));
    ck = ck || SUCCEEDED(LoadFromHDRFile(path, nullptr, texture));
    ck = ck || SUCCEEDED(LoadFromTGAFile(path,TGA_FLAGS_NONE, nullptr, texture));
    if (!ck) LoadFromWICFile(path, DirectX::WIC_FLAGS_NONE, nullptr, texture);

    return texture;
}


ComPtr<ID3D12Resource> ModuleResources::loadTexture(const std::filesystem::path& fp, const char* name)
{
    ScratchImage img = loadImage(fp);
    if (img.GetImageCount() == 0) return nullptr;

    return createTextureFromImage(img, name);
}

ComPtr<ID3D12Resource> ModuleResources::createTextureFromImage(const ScratchImage& img, const char* name)
{
    ComPtr<ID3D12Resource> texture;
    ID3D12Device4* device = app->getDX12Module()->getDevice();
    if (FAILED(CreateTexture(device, img.GetMetadata(), &texture)))
        return nullptr;

    //upload texture to gpu
    //create subresources
    UINT64 size = GetRequiredIntermediateSize(texture.Get(), 0, static_cast<UINT>(img.GetImageCount()));
    CD3DX12_HEAP_PROPERTIES uploadHeap(D3D12_HEAP_TYPE_UPLOAD);
    CD3DX12_RESOURCE_DESC bufferDesc = CD3DX12_RESOURCE_DESC::Buffer(size);
    ComPtr<ID3D12Resource> stagingBuffer;
    if (FAILED(device->CreateCommittedResource(&uploadHeap, D3D12_HEAP_FLAG_NONE, &bufferDesc,
                                               D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                               IID_PPV_ARGS(&stagingBuffer))))
        return nullptr;

    std::vector<D3D12_SUBRESOURCE_DATA> subData;
    if (FAILED(PrepareUpload(device, img.GetImages(), img.GetImageCount(), img.GetMetadata(), subData)))
        return nullptr;

    // Record on a dedicated command list: no shared state and no GPU wait, so
    // texture loading can run on the scene loading thread.
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList4> commandList;
    if (FAILED(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&allocator))) ||
        FAILED(device->CreateCommandList1(0, D3D12_COMMAND_LIST_TYPE_DIRECT, D3D12_COMMAND_LIST_FLAG_NONE,
                                          IID_PPV_ARGS(&commandList))) ||
        FAILED(commandList->Reset(allocator.Get(), nullptr)))
        return nullptr;

    UpdateSubresources(commandList.Get(),
                       texture.Get(),
                       stagingBuffer.Get(), 0, 0,
                       static_cast<UINT>(img.GetImageCount()), subData.data());

    CD3DX12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        texture.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    commandList->ResourceBarrier(1, &barrier);
    if (FAILED(commandList->Close()))
        return nullptr;

    if (name != nullptr)
        texture->SetName(std::wstring(name, name + strlen(name)).c_str());

    submitAsyncUpload(std::move(allocator), std::move(commandList), std::move(stagingBuffer));
    return texture;
}
