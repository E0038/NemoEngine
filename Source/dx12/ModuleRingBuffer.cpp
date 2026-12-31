#include "Globals.h"
#include "ModuleRingBuffer.h"

#include "Application.h"
#include "ModuleD3D12.h"
#include "ModuleResources.h"

#include <algorithm>
#include <limits>
#include <iterator>

ModuleRingBuffer::ModuleRingBuffer(ModuleD3D12* d3d12Module, const size_t capacity): d3d12(d3d12Module)
{
    if (capacity != 0 && capacity <= std::numeric_limits<size_t>::max() - (ALIGNMENT - 1))
        totalSize = (capacity + ALIGNMENT - 1) & ~(ALIGNMENT - 1);
}

bool ModuleRingBuffer::init()
{
    if (!d3d12 || !d3d12->getDevice() || totalSize == 0)
        return false;

    uploadBuffer = app->getResources()->createEmptyUploadBuffer(totalSize);
    if (!uploadBuffer)
        return false;

    // Keep the resource mapped for its entire lifetime. An empty read range
    // tells D3D12 that the CPU will not read from this upload resource.
    D3D12_RANGE readRange = { 0, 0 };
    void* mapped = nullptr;
    if (FAILED(uploadBuffer->Map(0, &readRange, &mapped)) || !mapped)
    {
        uploadBuffer.Reset();
        return false;
    }

    mappedData = static_cast<std::byte*>(mapped);
    head = 0;
    tail = 0;
    totalAllocatedMemory = 0;
    std::fill(std::begin(frameAllocated), std::end(frameAllocated), size_t{ 0 });
    return true;
}

void ModuleRingBuffer::preRender()
{
    if (!isInitialized() || !d3d12)
        return;

    // Application calls Module::preRender in registration order. This module
    // must be registered after ModuleD3D12, whose preRender waits for the fence
    // associated with the current backbuffer before we reclaim its old data.
    const unsigned backBufferIndex = d3d12->getCurrentBackBufferIdx();
    if (backBufferIndex >= FRAMES_IN_FLIGHT)
        return;

    const size_t bytesToReclaim = frameAllocated[backBufferIndex];
    if (bytesToReclaim == 0)
        return;

    // Allocations are reclaimed in FIFO order because swap-chain backbuffers
    // are reused in submission order. Include wrap padding in bytesToReclaim.
    advanceTail(bytesToReclaim);
    totalAllocatedMemory -= bytesToReclaim;
    frameAllocated[backBufferIndex] = 0;

    // When the ring becomes empty, normalize both cursors. This removes any
    // stale physical offset left by previous wrap-around operations.
    if (totalAllocatedMemory == 0)
    {
        head = 0;
        tail = 0;
    }
}

RingBufferAllocation ModuleRingBuffer::allocBuffer(const size_t requestedSize)
{
    RingBufferAllocation allocation;

    if (!isInitialized() || !d3d12 || requestedSize == 0)
        return allocation;

    const unsigned backBufferIndex = d3d12->getCurrentBackBufferIdx();
    if (backBufferIndex >= FRAMES_IN_FLIGHT)
        return allocation;

    size_t allocationSize = 0;
    if (!alignAllocationSize(requestedSize, allocationSize) || allocationSize > totalSize)
        return allocation;

    // Empty ring: start from offset zero, regardless of where the previous
    // allocation sequence happened to finish.
    if (totalAllocatedMemory == 0)
    {
        head = 0;
        tail = 0;
    }

    size_t paddingAtWrap = 0;

    if (tail > head)
    {
        // Free space is the contiguous interval [head, tail).
        if (allocationSize > tail - head)
            return allocation;
    }
    else if (tail < head)
    {
        // First try the remaining bytes at the end of the resource.
        if (allocationSize > totalSize - head)
        {
            // The skipped bytes are consumed by this frame too: they must be
            // included in its reclaim count or the tail accounting will drift.
            paddingAtWrap = totalSize - head;
            if (allocationSize > tail)
                return allocation;
        }
    }
    else
    {
        // A non-empty ring with equal cursors is full.
        return allocation;
    }

    // Guard the accounting additions against overflow and preserve the ring's
    // invariant: totalAllocatedMemory never exceeds totalSize.
    if (paddingAtWrap > totalSize - totalAllocatedMemory ||
        allocationSize > totalSize - totalAllocatedMemory - paddingAtWrap ||
        paddingAtWrap > std::numeric_limits<size_t>::max() - frameAllocated[backBufferIndex] ||
        allocationSize > std::numeric_limits<size_t>::max() - frameAllocated[backBufferIndex] - paddingAtWrap)
    {
        return allocation;
    }

    if (paddingAtWrap != 0)
        head = 0;

    const size_t allocationOffset = head;
    head += allocationSize;
    if (head == totalSize)
        head = 0;

    const size_t consumed = paddingAtWrap + allocationSize;
    totalAllocatedMemory += consumed;
    frameAllocated[backBufferIndex] += consumed;

    allocation.cpuAddress = mappedData + allocationOffset;
    allocation.gpuAddress = uploadBuffer->GetGPUVirtualAddress() + allocationOffset;
    allocation.size = allocationSize;
    return allocation;
}

bool ModuleRingBuffer::cleanUp()
{
    if (uploadBuffer && mappedData)
        uploadBuffer->Unmap(0, nullptr);

    mappedData = nullptr;
    uploadBuffer.Reset();
    head = 0;
    tail = 0;
    totalAllocatedMemory = 0;
    std::fill(std::begin(frameAllocated), std::end(frameAllocated), size_t{ 0 });
    return true;
}

bool ModuleRingBuffer::isInitialized() const noexcept
{
    return uploadBuffer != nullptr && mappedData != nullptr && totalSize != 0;
}

bool ModuleRingBuffer::alignAllocationSize(const size_t requested, size_t& aligned) noexcept
{
    if (requested == 0 || requested > std::numeric_limits<size_t>::max() - (ALIGNMENT - 1))
        return false;

    aligned = (requested + ALIGNMENT - 1) & ~(ALIGNMENT - 1);
    return true;
}

void ModuleRingBuffer::advanceTail(const size_t bytes) noexcept
{
    if (totalSize == 0)
        return;

    const size_t wrappedBytes = bytes % totalSize;
    tail += wrappedBytes;
    if (tail >= totalSize)
        tail -= totalSize;
}
