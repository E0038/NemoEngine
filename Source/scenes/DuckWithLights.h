#pragma once
#include "core/Scene.h"


class DuckWithLights : public Scene
{
public:
    bool init() override;
    void render(ID3D12GraphicsCommandList* commandList) override;
    bool destroy() override;
    // void drawUI() override;

    [[nodiscard]] const std::vector<Model*>* getModels() const override { return &models; };
    [[nodiscard]] const std::vector<Light*>* getLights() const override { return nullptr; };
    [[nodiscard]] Model* getDefaultSelectedModel() const override { return duckModel; };

private:
    // just to make the code more readable I was starting to get confused with the parameter magic numbers.
    enum RootParameter : UINT
    {
        ROOT_MVP = 0,
        ROOT_PER_INSTANCE,
        ROOT_PER_FRAME,
        ROOT_MATERIAL_SRV,
        ROOT_SAMPLER,
        ROOT_COUNT
    };

    bool loadLights();
    bool loadModel();
    bool createRootSignature(D3D12_GRAPHICS_PIPELINE_STATE_DESC& psoDesc);
    bool createPipelineState(D3D12_GRAPHICS_PIPELINE_STATE_DESC& psoDesc);

    std::vector<Model*> models;
    Model* duckModel = nullptr;
    Light* globalLight = nullptr; // keep unimplemented for now
    ComPtr<ID3D12RootSignature> rootSignature;
    ComPtr<ID3D12PipelineState> pso;
};
