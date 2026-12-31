#pragma once

#include "Globals.h"

#include <array>
#include <vector>
#include <chrono>
#include <unordered_map>

#include "imgui/ModuleUI.h"


class ModuleSampler;
class ModuleResources;
class ModuleCamera;
class ModuleShaderDescriptors;
class ModuleTargetDescriptors;
class ModuleD3D12;
class ModuleScenes;
class Module;
class ModuleRingBuffer;

class Application
{
public:
    Application(int argc, wchar_t** argv, void* hWnd);
    ~Application();

    bool init();
    void update();
    bool cleanUp();

    [[nodiscard]] float getFPS() const { return 1000.0f * float(MAX_FPS_TICKS) / tickSum; }
    [[nodiscard]] float getAvgElapsedMs() const { return tickSum / float(MAX_FPS_TICKS); }
    [[nodiscard]] uint64_t getElapsedMilis() const { return elapsedMilis; }
    [[nodiscard]] ModuleD3D12* getDX12Module() const { return d3d12;}
    [[nodiscard]] ModuleResources* getResources() const { return  resources;}
    [[nodiscard]] ModuleCamera* getCamera() const { return camera; }
    [[nodiscard]] ModuleShaderDescriptors*    getShaderDescriptors() const { return shaderDescriptors;  }
    [[nodiscard]] ModuleTargetDescriptors* getTargetDescriptors() const { return targetDescriptors; }
    [[nodiscard]] ModuleSampler* getSamplers() const { return  samplers;}
    [[nodiscard]] ModuleUI* getUI() const { return ui;}
    [[nodiscard]] ModuleScenes* getSceneModule() const { return sceneModule;}
    [[nodiscard]] HWND getWIN32WindowHandler() const { return hWnd;}
    [[nodiscard]] ModuleRingBuffer* getRingBuffer() const { return ringBuffer;}


    [[nodiscard]] bool isPaused() const { return paused; }

    bool setPaused(const bool p)
    {
        paused = p;
        return paused;
    }


private:
    enum { MAX_FPS_TICKS = 140 };

    typedef std::array<uint64_t, MAX_FPS_TICKS> TickList;

    std::vector<Module*> modules;
    ModuleD3D12* d3d12;
    ModuleResources* resources;
    ModuleTargetDescriptors* targetDescriptors;
    ModuleShaderDescriptors* shaderDescriptors;
    ModuleCamera* camera;
    ModuleSampler* samplers;
    ModuleUI* ui;
    ModuleScenes* sceneModule;
    uint64_t lastMilis = 0;
    TickList tickList;
    uint64_t tickIndex;
    uint64_t tickSum = 0;
    uint64_t elapsedMilis = 0;
    bool paused = false;
    HWND hWnd;
    ModuleRingBuffer* ringBuffer;
};

extern Application* app;
