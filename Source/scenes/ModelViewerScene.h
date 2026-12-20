#pragma once
#include <future>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include "core/Scene.h"

class ModelViewerScene : public Scene
{
public:
    bool init() override;
    void render(ID3D12GraphicsCommandList* commandList) override;
    bool destroy() override;

    [[nodiscard]] const std::vector<Model*>* getModels() const override { return &models; }
    [[nodiscard]] const std::vector<Light*>* getLights() const override { return nullptr; }
    void drawUI() override;

private:
    bool createRootSignature(D3D12_GRAPHICS_PIPELINE_STATE_DESC& psoDesc);
    bool createPipelineState(D3D12_GRAPHICS_PIPELINE_STATE_DESC& psoDesc);

    void requestPick();
    void pickOnWorker();
    void processPickedPath();
    void startAsyncLoadModel(const std::string& path);
    void processFinishedModelLoad();

    std::vector<Model*> models;
    Light* globalLight = nullptr; // keep unimplemented for now
    ComPtr<ID3D12RootSignature> rootSignature;
    ComPtr<ID3D12PipelineState> pso;

    // The file dialog runs on its own STA thread: showing a modal dialog on
    // the main thread would run a nested message loop and re-enter
    // app->update() in the middle of an ImGui frame.
    std::jthread pickerThread;
    std::mutex pickMutex;
    std::optional<std::string> pickedPath;
    bool pickInProgress = false; // guarded by pickMutex

    std::future<std::unique_ptr<Model>> modelLoadFuture;
    bool modelLoading = false;
    std::string loadingModelName;
};
