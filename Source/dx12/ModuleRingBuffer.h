#pragma once

#include "Globals.h"
#include "Module.h"

#include <cstddef>
#include <cstdint>

class ModuleD3D12;

struct RingBufferAllocation
{
    void* cpuAddress = nullptr;
    D3D12_GPU_VIRTUAL_ADDRESS gpuAddress = 0;
    size_t size = 0;

    [[nodiscard]] explicit operator bool() const noexcept
    {
        return cpuAddress != nullptr && gpuAddress != 0 && size != 0;
    }
};

class ModuleRingBuffer : public Module
{
public:
    static constexpr size_t DEFAULT_CAPACITY = 10ull<<20; //note to Michel: it's 10MiB seams to be a bit large it's this correct?
    static constexpr size_t ALIGNMENT = D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT;
    explicit ModuleRingBuffer(ModuleD3D12* d3d12, size_t capacity = DEFAULT_CAPACITY);
    bool init() override;
    void preRender() override;
    bool cleanUp() override;

    [[nodiscard]] RingBufferAllocation allocBuffer(size_t requestedSize);
    [[nodiscard]] size_t getCapacity() const noexcept { return totalSize; }
    [[nodiscard]] size_t getTotalAllocatedMemory() const noexcept { return totalAllocatedMemory; }
    [[nodiscard]] size_t getHead() const noexcept { return head; }
    [[nodiscard]] size_t getTail() const noexcept { return tail; }

private:
    [[nodiscard]] bool isInitialized() const noexcept;
    [[nodiscard]] static bool alignAllocationSize(size_t requested, size_t& aligned) noexcept;
    void advanceTail(size_t bytes) noexcept;

    ModuleD3D12* d3d12 = nullptr;
    ComPtr<ID3D12Resource> uploadBuffer;
    std::byte* mappedData = nullptr;

    size_t totalSize = 0;
    size_t head = 0;
    size_t tail = 0;
    size_t totalAllocatedMemory = 0;
    size_t frameAllocated[FRAMES_IN_FLIGHT] = {};
};
