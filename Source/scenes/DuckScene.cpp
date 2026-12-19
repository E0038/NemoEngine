#include "Globals.h"

#include "DuckScene.h"

#include "Application.h"
#include "core/Model.h"
#include "dx12/ModuleCamera.h"
#include "dx12/ModuleD3D12.h"
#include "dx12/debug/DebugDrawPass.h"

bool DuckScene::loadLights()
{
    return true; //for now not implemented focus on loading the duck 1st
}

bool DuckScene::loadModel()
{

}

bool DuckScene::createRootSignature()
{
}

bool DuckScene::createPipelineState()
{

}

bool DuckScene::init()
{
    bool ok = true;
    auto dx12 = app->getDX12Module();
    auto device = dx12->getDevice();

    ok  = createRootSignature();
    ok = ok && createPipelineState();
    ok = ok && loadModel();
    ok = ok && loadLights();

    if (ok)
    {
        debugDrawPass = std::make_unique<DebugDrawPass>(device, app->getDX12Module()->getDrawCommandQueue());
    }

    if (ok)
    {
        ok = renderTarget.create(dx12->getDevice(), dx12->getImGUI(),dx12->getWindowWidth(), dx12->getWindowHeight());
    }
    return ok;
}

void DuckScene::render(ID3D12GraphicsCommandList* commandList)
{
    if (!renderTarget.isValid())
        return;

    auto descriptors = app->getShaderDescriptors();
    auto camera = app->getCamera();
    auto samplers = app->getSamplers();

    const LONG width = static_cast<LONG>(renderTarget.getWidth());
    const LONG height = static_cast<LONG>(renderTarget.getHeight());

    Matrix model = Matrix::Identity;
    Matrix view = camera->getViewMatrix();
    // Use the scene target aspect instead of the window aspect so the image
    // displayed inside the Scene widget is not stretched.
    Matrix proj = Matrix::CreatePerspectiveFieldOfView(camera->getFov(), renderTarget.getAspectRatio(),
                                                       camera->getNearPlane(), camera->getFarPlane());
    Matrix mvp = model * view * proj;

    renderTarget.begin(commandList);

    D3D12_VIEWPORT viewport{
        .TopLeftX = 0.0, .TopLeftY = 0.0,
        .Width = static_cast<float>(width), .Height = static_cast<float>(height),
        .MinDepth = 0.0, .MaxDepth = 1.0
    };
    D3D12_RECT scissor{.left = 0, .top = 0, .right = width, .bottom = height};

    float clearColor[] = {0.2f, 0.2f, 0.2f, 1.0f};
    D3D12_CPU_DESCRIPTOR_HANDLE rt = renderTarget.getRTV();
    D3D12_CPU_DESCRIPTOR_HANDLE ds = renderTarget.getDSV();
    commandList->ClearDepthStencilView(ds, D3D12_CLEAR_FLAG_DEPTH | D3D12_CLEAR_FLAG_STENCIL, 1.0f, 0, 0, nullptr);
    commandList->RSSetViewports(1, &viewport);
    commandList->RSSetScissorRects(1, &scissor);
    commandList->OMSetRenderTargets(1, &rt, false, &ds);
    commandList->ClearRenderTargetView(rt, clearColor, 0, nullptr);
    commandList->SetPipelineState(pso.Get());
    commandList->SetGraphicsRootSignature(rootSignature.Get());
    commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST); // set the primitive topology
    commandList->IASetVertexBuffers(0, 1, &vertexBufferView);

    ID3D12DescriptorHeap* descriptorHeaps[] = {descriptors->getHeap().Get(), samplers->getHeap().Get()};
    commandList->SetDescriptorHeaps(2, descriptorHeaps);
    commandList->SetGraphicsRoot32BitConstants(0, sizeof(Matrix) / sizeof(UINT32), &mvp, 0);
    commandList->SetGraphicsRootDescriptorTable(1, shaderTable.getGPUHandle(selectedTexture));
    commandList->SetGraphicsRootDescriptorTable(2, samplers->GetGPUHandle(samplerType));

    commandList->DrawInstanced(6, 1, 0, 0);

    auto opt = app->getUI()->getSceneOptions();
    //debug draw
    if (opt.flags & ModuleUI::SCENE_SHOW_GRID)
        dd::xzSquareGrid(-10.0f, 10.0f, 0.0f, 1.0f, dd::colors::LightGray);
    if (opt.flags & ModuleUI::SCENE_SHOW_GRID)
    {
        Matrix axisMat = Matrix(Vector3(1, 0, 0), Vector3(0, 1, 0), Vector3(-1.0f, -1.0f, 0));
        dd::axisTriad(ddConvert(axisMat), 0.1f, 1.0f);
    }

    debugDrawPass->record(commandList, static_cast<uint32_t>(width), static_cast<uint32_t>(height), view, proj);

    renderTarget.end(commandList);
}

bool DuckScene::destroy()
{
    duckModel->destroy();
    globalLight->destroy();
    pso->Release();
    rootSignature->Release();
    debugDrawPass.release();
    return true;
}
