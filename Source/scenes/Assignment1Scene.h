#pragma once
#include "Globals.h"
#include "core/Scene.h"
#include "../dx12/RenderTarget.h"
#include "dx12/ModuleSampler.h"
#include "dx12/ShaderTable.h"
#include "dx12/debug/DebugDrawPass.h"

class Assignment1Scene : public Scene
{
public:
    bool init() override;
    void update() override;
    void render(ID3D12GraphicsCommandList* commandList) override;
    bool destroy() override;
    void drawUI() override;

    [[nodiscard]] std::vector<GameObject*> getGameObjects() const override { return {}; }
    [[nodiscard]] std::vector<Light*> getLights() const override { return {}; }
    [[nodiscard]] std::vector<Model*> getModels() const override { return {}; }

private:
    bool init_createRootSig(D3D12_GRAPHICS_PIPELINE_STATE_DESC& psoDesc);
    bool init_createPSOInput(D3D12_GRAPHICS_PIPELINE_STATE_DESC& psoDesc);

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
};
