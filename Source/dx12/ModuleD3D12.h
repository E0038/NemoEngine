#pragma once
#include "Globals.h"
#include <dxgi1_6.h>

#include <atomic>
#include <mutex>

#include "imgui/ImGuiPass.h"
#include "Module.h"
#include "debug/DebugDrawPass.h"


class ModuleD3D12 : public Module
{
public:
    explicit ModuleD3D12(HWND h_wnd)
        : hWnd(h_wnd)
    {
    }

    void setWindowSize();
    void resize();

    bool init() override;
    void preRender() override;
    void postRender() override;
    void render() override;
    bool cleanUp() override;
    [[nodiscard]] HWND getHWnd() const { return hWnd; }
    [[nodiscard]] IDXGISwapChain4* getSwapChain() const { return swapChain.Get(); }
    [[nodiscard]] IDXGIAdapter4* getAdapter() const { return adapter.Get(); }
    [[nodiscard]] ID3D12Device5* getDevice() const { return device.Get(); }
    [[nodiscard]] ID3D12GraphicsCommandList* getCommandList() const { return commandList.Get(); }

    [[nodiscard]] ID3D12CommandAllocator* getCommandAllocator() const
    {
        return commandAllocators[currentBackBufferIdx].Get();
    }

    [[nodiscard]] ID3D12Resource* getBackBuffer() const { return backBuffers[currentBackBufferIdx].Get(); }
    [[nodiscard]] ID3D12CommandQueue* getDrawCommandQueue() const { return drawCommandQueue.Get(); }
    // Serializes command queue submissions (ExecuteCommandLists/Signal) between
    // the main thread and the scene loading thread.
    [[nodiscard]] std::mutex& getGpuMutex() { return gpuMutex; }
    [[nodiscard]] D3D12_CPU_DESCRIPTOR_HANDLE getRenderTargetDescriptor() const;

    [[nodiscard]] unsigned getCurrentBackBufferIdx() const { return currentBackBufferIdx; }
    [[nodiscard]] ID3D12Fence* getDrawFence() const { return drawFence.Get(); }
    [[nodiscard]] unsigned getWindowHeight() const { return wHeight; }
    [[nodiscard]] unsigned getWindowWidth() const { return wWidth; }
    [[nodiscard]] unsigned getFrameIdx() const { return currentFrameIndex; }
    [[nodiscard]] unsigned getLastCompletedFrame() const { return lastCompletedFrame; }

    [[nodiscard]] ImGuiPass* getImGUI() const { return imGui; }
    void flush();
    [[nodiscard]] ID3D12CommandQueue* getCommandQueue() const { return drawCommandQueue.Get(); }
    [[nodiscard]] DebugDrawPass* getDebugDraw() const { return debugDrawPass.get(); }
    [[nodiscard]] ComPtr<ID3D12Resource> getDepthStencilBuffer() { return depthStencilBuffer; }
    [[nodiscard]] ComPtr<ID3D12DescriptorHeap> getDepthDescriptor() { return depthDescriptorHeap; }

private:
    [[nodiscard]] bool enableDebug() const;
    bool createDevice();
    bool createDrawCommandQueue();
    bool createSwapChain();
    bool createRenderTargets();
    bool createCommandAllocator();
    bool createDrawFence();
    bool createDepthStencil();

    unsigned wHeight = 0;
    unsigned wWidth = 0;
    HWND hWnd;
    ComPtr<IDXGIFactory6> factory;
    ComPtr<IDXGIAdapter4> adapter;
    ComPtr<ID3D12Device5> device;
    ComPtr<IDXGISwapChain4> swapChain;
    ComPtr<ID3D12DescriptorHeap> renderTargetDescriptorHeap;
    ComPtr<ID3D12DescriptorHeap> depthDescriptorHeap;
    ComPtr<ID3D12Resource> backBuffers[FRAMES_IN_FLIGHT];
    ComPtr<ID3D12CommandAllocator> commandAllocators[FRAMES_IN_FLIGHT];
    ComPtr<ID3D12GraphicsCommandList4> commandList;
    ComPtr<ID3D12CommandQueue> drawCommandQueue;
    ComPtr<ID3D12Resource> depthStencilBuffer;
    ComPtr<ID3D12Fence1> drawFence;

    ImGuiPass* imGui;

    unsigned currentBackBufferIdx = 0;
    unsigned drawFenceCounter = 0;
    unsigned drawFenceValues[FRAMES_IN_FLIGHT] = {0, 0, 0};
    unsigned frameValues[FRAMES_IN_FLIGHT] = {0, 0, 0};
    // Read from the loading thread (getFrameIdx/getLastCompletedFrame), so they
    // must be atomic while the main thread updates them.
    std::atomic<unsigned> currentFrameIndex{0};
    std::atomic<unsigned> lastCompletedFrame{0};
    int allowTearing = 0;
    HANDLE drawEvent = nullptr;
    std::unique_ptr<DebugDrawPass> debugDrawPass;
    std::mutex gpuMutex;
};
