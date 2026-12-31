#include "Globals.h"

#include "DuckWithLights.h"

#include <cstddef>

#include "Application.h"
#include "core/Model.h"
#include "dx12/ModuleCamera.h"
#include "dx12/ModuleD3D12.h"
#include "dx12/ModuleSampler.h"
#include "dx12/ModuleShaderDescriptors.h"
#include "dx12/debug/DebugDrawPass.h"
#include "dx12/util/ReadData.h"

bool DuckWithLights::loadLights()
{
    return true; //for now not implemented focus on loading the duck 1st
}

bool DuckWithLights::loadModel()
{
    duckModel = new Model();
    if (!duckModel->load("Assets/Models/Duck/Duck.gltf"))
        return false;
    models = {duckModel};
    return true;
}

bool DuckWithLights::createRootSignature(D3D12_GRAPHICS_PIPELINE_STATE_DESC& psoDesc)
{
    auto device = app->getDX12Module()->getDevice();

    CD3DX12_ROOT_SIGNATURE_DESC rootSignatureDesc;
    CD3DX12_ROOT_PARAMETER rootParameters[5] = {};
    CD3DX12_DESCRIPTOR_RANGE srvRange, sampRange;
    srvRange.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0); // t0
    sampRange.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER, 4, 0); // s0 (samplers need their own table)
    rootParameters[0].InitAsConstants(sizeof(Matrix) / sizeof(UINT32), 0, 0, D3D12_SHADER_VISIBILITY_VERTEX);
    rootParameters[1].InitAsConstantBufferView(1, 0, D3D12_SHADER_VISIBILITY_ALL);
    rootParameters[2].InitAsConstantBufferView(2, 0, D3D12_SHADER_VISIBILITY_ALL);
    rootParameters[3].InitAsDescriptorTable(1, &srvRange, D3D12_SHADER_VISIBILITY_PIXEL);
    rootParameters[4].InitAsDescriptorTable(1, &sampRange, D3D12_SHADER_VISIBILITY_PIXEL);
    rootSignatureDesc.Init(5, rootParameters, 0, nullptr, D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT);

    ComPtr<ID3DBlob> blob;
    if (FAILED(D3D12SerializeRootSignature(&rootSignatureDesc, D3D_ROOT_SIGNATURE_VERSION_1, &blob, nullptr)))
        return false;
    if (FAILED(
        device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&rootSignature))))
        return false;
    psoDesc = {};

    psoDesc.pRootSignature = rootSignature.Get();
    return true;
}

bool DuckWithLights::createPipelineState(D3D12_GRAPHICS_PIPELINE_STATE_DESC& psoDesc)
{
    auto device = app->getDX12Module()->getDevice();
    // Mesh::Vertex exactly.
    D3D12_INPUT_ELEMENT_DESC layout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {
            "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(Mesh::Vertex, texCoord0),
            D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0
        },
     {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, D3D12_APPEND_ALIGNED_ELEMENT, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}
    };

    //shaders
    auto dataVS = DX::ReadData(L"DuckVS.cso");
    auto dataPS = DX::ReadData(L"DuckPS.cso");
    psoDesc.VS = {.pShaderBytecode = dataVS.data(), .BytecodeLength = dataVS.size()};
    psoDesc.PS = {.pShaderBytecode = dataPS.data(), .BytecodeLength = dataPS.size()};
    psoDesc.InputLayout = {
        .pInputElementDescs = layout,
        .NumElements = sizeof(layout) / sizeof(D3D12_INPUT_ELEMENT_DESC)
    };
    psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    psoDesc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
    psoDesc.NumRenderTargets = 1;
    psoDesc.SampleDesc = {.Count = 1, .Quality = 0};
    psoDesc.SampleMask = 0xffffffff;
    psoDesc.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
    psoDesc.RasterizerState.FrontCounterClockwise = TRUE; // glTF front faces are counter-clockwise
    psoDesc.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
    psoDesc.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
    psoDesc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
    // psoDesc.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
    psoDesc.NumRenderTargets = 1;
    return SUCCEEDED(device->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&pso)));
}

bool DuckWithLights::init()
{
    auto dx12 = app->getDX12Module();
    D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc;
    bool ok = true;

    ok = ok && loadModel();
    ok = ok && loadLights();
    ok = ok && createRootSignature(psoDesc);
    ok = ok && createPipelineState(psoDesc);

    if (ok)
    {
        ok = renderTarget.create(dx12->getDevice(), dx12->getImGUI(), dx12->getWindowWidth(), dx12->getWindowHeight());
    }
    return ok;
}

void DuckWithLights::render(ID3D12GraphicsCommandList* commandList)
{
    if (!renderTarget.isValid())
        return;

    auto descriptors = app->getShaderDescriptors();
    auto camera = app->getCamera();
    auto samplers = app->getSamplers();

    const LONG width = static_cast<LONG>(renderTarget.getWidth());
    const LONG height = static_cast<LONG>(renderTarget.getHeight());

    Matrix view = camera->getViewMatrix();
    // Use the scene target aspect instead of the window aspect so the image
    // displayed inside the Scene widget is not stretched.
    Matrix proj = Matrix::CreatePerspectiveFieldOfView(camera->getFov(), renderTarget.getAspectRatio(),
                                                       camera->getNearPlane(), camera->getFarPlane());

    const Matrix modelTransform = duckModel ? duckModel->getTransform() : Matrix::Identity;

    renderTarget.begin(commandList);
    //inside rt
    {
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

        ID3D12DescriptorHeap* descriptorHeaps[] = {descriptors->getHeap().Get(), samplers->getHeap().Get()};
        commandList->SetDescriptorHeaps(2, descriptorHeaps);
        commandList->SetGraphicsRootDescriptorTable(2, samplers->GetGPUHandle(ModuleSampler::LINEAR_WRAP));

        if (duckModel)
        {
            for (const Model::MeshInstance& instance : duckModel->getMeshInstances())
            {
                if (!instance.mesh || !instance.mesh->isValid())
                    continue;

                const Matrix mvp = instance.transformations * modelTransform * view * proj;
                commandList->SetGraphicsRoot32BitConstants(0, sizeof(Matrix) / sizeof(UINT32), &mvp, 0);

                if (instance.material && instance.material->getShaderTable())
                    commandList->SetGraphicsRootDescriptorTable(
                        1,
                        instance.material->getShaderTable().getGPUHandle(Material::TEX_SLOT_BASE_COLOUR)
                    );

                instance.mesh->draw(commandList);
            }
        }
        drawDebugSelectionBox();

        auto opt = app->getUI()->getSceneOptions();
        //debug draw
        if (opt.flags & ModuleUI::SCENE_SHOW_GRID)
            dd::xzSquareGrid(-10.0f, 10.0f, 0.0f, 1.0f, dd::colors::LightGray);
        if (opt.flags & ModuleUI::SCENE_SHOW_AXIS)
        {
            Matrix axisMat = Matrix(Vector3(1, 0, 0), Vector3(0, 1, 0), Vector3(-1.0f, -1.0f, 0));
            dd::axisTriad(ddConvert(axisMat), 0.1f, 1.0f);
        }

        app->getDX12Module()->getDebugDraw()->record(commandList, static_cast<uint32_t>(width),
                                                     static_cast<uint32_t>(height), view, proj);
    }

    renderTarget.end(commandList);
}

bool DuckWithLights::destroy()
{
    renderTarget.destroy();
    if (duckModel)
    {
        duckModel->destroy();
        delete duckModel;
        duckModel = nullptr;
    }
    models.clear();
    if (globalLight)
    {
        globalLight->destroy();
        delete globalLight;
        globalLight = nullptr;
    }
    pso.Reset();
    rootSignature.Reset();
    return true;
}
