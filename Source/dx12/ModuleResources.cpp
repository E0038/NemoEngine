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

    bool ok = SUCCEEDED(
        device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&commandAllocator)));
    ok = ok && SUCCEEDED(
        device->CreateCommandList1(0, D3D12_COMMAND_LIST_TYPE_DIRECT, D3D12_COMMAND_LIST_FLAG_NONE, IID_PPV_ARGS(&
            commandList)));
    ok = ok && SUCCEEDED(commandList->Reset(commandAllocator.Get(), nullptr));

    return ok;
}

void ModuleResources::preRender()
{
    if (ModuleD3D12* d3d12 = app->getDX12Module())
        collectGarbage(d3d12->getLastCompletedFrame());
}

bool ModuleResources::cleanUp()
{
    if (ModuleD3D12* d3d12 = app->getDX12Module())
        d3d12->flush();
    deferredReleases.clear();
    allocatedBuffers.clear();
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


ComPtr<ID3D12Resource> ModuleResources::createDefaultBuffer(const void* data, size_t size, const char* name) const
{
    if (size == 0) size = sizeof(data);

    auto defBuff = createEmptyDefaultBuffer(size, name);
    auto uploadBuff = createEmptyUploadBuffer(size, "tmp_upload_buff");

    ModuleD3D12* d3d12 = app->getDX12Module();
    auto queue = d3d12->getDrawCommandQueue();

    BYTE* pData = nullptr;
    CD3DX12_RANGE readRange(0, 0);
    uploadBuff->Map(0, &readRange, reinterpret_cast<void**>(&pData));
    memcpy(pData, data, size);
    uploadBuff->Unmap(0, nullptr);
    commandList->CopyBufferRegion(defBuff.Get(), 0, uploadBuff.Get(), 0, size);
    commandList->Close();

    ID3D12CommandList* commandLists[] = {commandList.Get()};

    queue->ExecuteCommandLists(std::size(commandLists), commandLists);

    d3d12->flush();

    commandAllocator->Reset();
    commandList->Reset(commandAllocator.Get(), nullptr);

    return defBuff;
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


ComPtr<ID3D12Resource> ModuleResources::loadTexture(const std::filesystem::path& fp, const char* name) const
{
    ScratchImage img = loadImage(fp);
    if (img.GetImageCount() == 0) return nullptr;

    return createTextureFromImage(img, name);
}

ComPtr<ID3D12Resource> ModuleResources::createTextureFromImage(const ScratchImage& img, const char* name) const
{
    ComPtr<ID3D12Resource> texture;
    auto device = app->getDX12Module()->getDevice();
    bool ck = SUCCEEDED(CreateTexture(device, img.GetMetadata(), &texture));
    if (ck)
    {
        //upload texture to gpu
        //create subresources
        UINT64 size = GetRequiredIntermediateSize(texture.Get(), 0, static_cast<UINT>(img.GetImageCount()));
        CD3DX12_HEAP_PROPERTIES uploadHeap(D3D12_HEAP_TYPE_UPLOAD);
        CD3DX12_RESOURCE_DESC bufferDesc = CD3DX12_RESOURCE_DESC::Buffer(size);
        ComPtr<ID3D12Resource> stagingBuffer;
        device->CreateCommittedResource(&uploadHeap, D3D12_HEAP_FLAG_NONE, &bufferDesc,
                                        D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&stagingBuffer));
        std::vector<D3D12_SUBRESOURCE_DATA> subData;
        ck = SUCCEEDED(PrepareUpload(device,img.GetImages(),img.GetImageCount(),img.GetMetadata(),subData));

        ck && UpdateSubresources(commandList.Get(),
                                 texture.Get(),
                                 stagingBuffer.Get(), 0, 0,
                                 static_cast<UINT>(img.GetImageCount()), subData.data());
        //execute
        if (ck)
        {
            CD3DX12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
                texture.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            commandList->ResourceBarrier(1, &barrier);
            commandList->Close();
            ID3D12CommandList* commandLists[] = {commandList.Get()};
            ID3D12CommandQueue* queue = app->getDX12Module()->getDrawCommandQueue();

            queue->ExecuteCommandLists(std::size(commandLists), commandLists);

            app->getDX12Module()->flush();

            commandAllocator->Reset();
            ck = SUCCEEDED(commandList->Reset(commandAllocator.Get(), nullptr));
            if (name != nullptr)
                texture->SetName(std::wstring(name, name + strlen(name)).c_str());

            return ck ? texture : nullptr;
        }
    }

    return nullptr;
}
