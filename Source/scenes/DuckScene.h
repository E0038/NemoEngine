#pragma once
#include "core/Model.h"
#include "core/Scene.h"
#include "dx12/debug/DebugDrawPass.h"

class DuckScene : public Scene
{
public:

    bool init() override;
    void render(ID3D12GraphicsCommandList* commandList) override;
    bool destroy() override;
    // void drawUI() override;

    [[nodiscard]] std::vector<Model*> getModels() const override { return {duckModel}; };
    [[nodiscard]] std::vector<Light*> getLights() const override { return {globalLight}; };
    [[nodiscard]] GameObject* getObjectSelected() const override { return duckModel; };

private:
    bool loadLights();
    bool loadModel();
    bool createRootSignature(D3D12_GRAPHICS_PIPELINE_STATE_DESC& psoDesc);
    bool createPipelineState(D3D12_GRAPHICS_PIPELINE_STATE_DESC& psoDesc);

    Model* duckModel = nullptr;
    Light* globalLight = nullptr; // keep unimplemented for now
    ComPtr<ID3D12RootSignature> rootSignature;
    ComPtr<ID3D12PipelineState> pso;
};
