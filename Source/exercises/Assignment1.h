#pragma once
#include "Globals.h"
#include "Module.h"
#include "dx12/ModuleSampler.h"
#include "dx12/ModuleScenes.h"
#include "dx12/ShaderTable.h"
#include "dx12/debug/DebugDrawPass.h"

class Assignment1: public Module
{
public:
    bool init_createRootSig(D3D12_GRAPHICS_PIPELINE_STATE_DESC& psoDesc);
    bool init_createPSOInput(D3D12_GRAPHICS_PIPELINE_STATE_DESC& psoDesc);
    bool init() override;
    void ImguiOptions();
    void render() override;
    void update() override;

private:
    ComPtr<ID3D12Resource> vertexBuffer;
    D3D12_VERTEX_BUFFER_VIEW vertexBufferView = {};
    ComPtr<ID3D12Resource> dogTexture;
    ComPtr<ID3D12Resource> otherTexture;
    ShaderTable shaderTable;
    ComPtr<ID3D12Resource> bufferUploadHeap;
    ComPtr<ID3D12RootSignature> rootSignature;
    ComPtr<ID3D12PipelineState> pso;

    std::unique_ptr<DebugDrawPass> debugDrawPass;
    bool showAxis = true;
    bool showGrid = true;
    int samplerType = ModuleSampler::SampleTypes::LINEAR_WRAP;
    int selectedTexture = 0;
    uint32_t sceneId = ModuleScenes::INVALID_SCENE_ID;
};

