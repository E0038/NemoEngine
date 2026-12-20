#pragma once
#include "Globals.h"
#include "ModuleD3D12.h"

class ShaderTable
{

public:

    ShaderTable() = default;
    ShaderTable(unsigned int handle, unsigned int* refCount) : handle(handle), refCount(refCount) { addRef(); }
    ShaderTable(const ShaderTable& other) : handle(other.handle), refCount(other.refCount) { addRef(); }
    ShaderTable(ShaderTable&& other) noexcept : handle(other.handle), refCount(other.refCount) { other.handle = 0; other.refCount = nullptr; }
    ~ShaderTable() { release(); }

    ShaderTable& operator=(const ShaderTable& other);
    ShaderTable& operator=(ShaderTable&& other) noexcept ;

    operator bool() const;

    void createConstantBufferView(ID3D12Resource* resource, UINT8 slot = 0) const;
    void createTextureShaderResourceView(ID3D12Resource* resource, UINT8 slot = 0) const;
    void createTextureUnorderedAccessView(ID3D12Resource* resource, UINT8 slot = 0) const;
    void createTexture2D_ShaderResourceView(ID3D12Resource* resource, DXGI_FORMAT format, UINT8 slot = 0) const;
    void createTexture2D_ShaderResourceView(ID3D12Resource* resource, UINT arraySlice, UINT mipSlice, UINT8 slot = 0) const;
    void createCubeTextureSRV(ID3D12Resource* resource, UINT8 slot = 0) const;
    void createNullTexture2D_SRV(UINT8 slot = 0) const;

    [[nodiscard]] D3D12_GPU_DESCRIPTOR_HANDLE getGPUHandle(UINT8 slot = 0) const;
    [[nodiscard]] D3D12_CPU_DESCRIPTOR_HANDLE getCPUHandle(UINT8 slot = 0) const;

    void reset()
    {
        release();
        handle = 0;
        refCount = nullptr;
    }

private:
    void release();
    void addRef();

    unsigned int  handle = 0;
    unsigned int* refCount = nullptr;

};

