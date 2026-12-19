#pragma once
#include "core/Scene.h"
#include "dx12/debug/DebugDrawPass.h"

class DuckScene : public Scene
{
public:

    bool init() override;
    void render(ID3D12GraphicsCommandList* commandList) override;
    bool destroy() override;
    // void drawUI() override;
    [[nodiscard]] std::vector<GameObject*> getGameObjects() const override
    {
        return {duckModel, globalLight};
    }
    [[nodiscard]] std::vector<Model*> getModels() const override { return {duckModel}; };
    [[nodiscard]] std::vector<Light*> getLights() const override { return {globalLight}; };

private:
    bool loadLights();
    bool loadModel();
    bool createRootSignature();
    bool createPipelineState();



    Model* duckModel = nullptr;
    Light* globalLight = nullptr; // keep unimplemented for now
    std::unique_ptr<DebugDrawPass> debugDrawPass;
    ComPtr<ID3D12RootSignature> rootSignature;
    ComPtr<ID3D12PipelineState> pso;
};
