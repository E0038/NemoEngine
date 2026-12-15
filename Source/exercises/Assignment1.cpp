#include "Globals.h"
#include "Assignment1.h"

#include "Application.h"
#include "dx12/ModuleCamera.h"
#include "dx12/debug/DebugDrawPass.h"
#include "dx12/util/ReadData.h"
#include "dx12/ModuleD3D12.h"
#include "dx12/ModuleResources.h"
#include "dx12/ModuleSampler.h"
#include "dx12/ModuleShaderDescriptors.h"
#include "input/Keyboard.h"

struct Vertex
{
    Vector3 position;
    Vector2 uv;
};

bool Assignment1::init_createRootSig(D3D12_GRAPHICS_PIPELINE_STATE_DESC& psoDesc)
{
    auto device = app->getDX12Module()->getDevice();

    CD3DX12_ROOT_SIGNATURE_DESC rootSignatureDesc;
    CD3DX12_ROOT_PARAMETER rootParameters[3] = {};
    CD3DX12_DESCRIPTOR_RANGE srvRange, sampRange;
    srvRange.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0); // t0
    sampRange.Init(D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER, 4, 0); // s0 (samplers need their own table)
    rootParameters[0].InitAsConstants(sizeof(Matrix) / sizeof(UINT32), 0, 0, D3D12_SHADER_VISIBILITY_VERTEX);
    rootParameters[1].InitAsDescriptorTable(1, &srvRange, D3D12_SHADER_VISIBILITY_PIXEL);
    rootParameters[2].InitAsDescriptorTable(1, &sampRange, D3D12_SHADER_VISIBILITY_PIXEL);
    rootSignatureDesc.Init(3, rootParameters, 0, nullptr, D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT);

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

bool Assignment1::init_createPSOInput(D3D12_GRAPHICS_PIPELINE_STATE_DESC& psoDesc)
{
    auto device = app->getDX12Module()->getDevice();
    D3D12_INPUT_ELEMENT_DESC layout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {
            "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, D3D12_APPEND_ALIGNED_ELEMENT,
            D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0
        }
    };

    //shaders
    auto dataVS = DX::ReadData(L"Ex4VS.cso");
    auto dataPS = DX::ReadData(L"Ex4PS.cso");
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
    psoDesc.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
    // psoDesc.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
    psoDesc.NumRenderTargets = 1;
    return SUCCEEDED(device->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&pso)));
}

bool Assignment1::init()
{
    auto device = app->getDX12Module()->getDevice();

    Vertex vertexData[6] =
    {
        {.position = Vector3(-1.0f, -1.0f, 0.0f), .uv = Vector2(-0.2f, 1.2f)},
        {.position = Vector3(-1.0f, 1.0f, 0.0f), .uv = Vector2(-0.2f, -0.2f)},
        {.position = Vector3(1.0f, 1.0f, 0.0f), .uv = Vector2(1.2f, -0.2f)},
        {.position = Vector3(-1.0f, -1.0f, 0.0f), .uv = Vector2(-0.2f, 1.2f)},
        {.position = Vector3(1.0f, 1.0f, 0.0f), .uv = Vector2(1.2f, -0.2f)},
        {.position = Vector3(1.0f, -1.0f, 0.0f), .uv = Vector2(1.2f, 1.2f)}
    };
    vertexBuffer = app->getResources()->createDefaultBuffer(&vertexData, sizeof(vertexData), "Ex4Buffer");

    vertexBufferView.BufferLocation = vertexBuffer->GetGPUVirtualAddress();
    vertexBufferView.StrideInBytes = sizeof(Vertex);
    vertexBufferView.SizeInBytes = sizeof(vertexData);

    //root signature
    D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc;
    bool ok = init_createRootSig(psoDesc);
    ok = ok && init_createPSOInput(psoDesc);

    if (ok)
    {
        ModuleShaderDescriptors* descriptors = app->getShaderDescriptors();

        dogTexture = app->getResources()->loadTexture("Assets/Textures/dog.dds");
        otherTexture = app->getResources()->loadTexture("Assets/Textures/wood_nomaps.jpg");
        ok = dogTexture && dogTexture != nullptr;

        if (ok)
        {
            shaderTable = descriptors->allocTable();
            shaderTable.createTextureShaderResourceView(dogTexture.Get(), 0);
            shaderTable.createTextureShaderResourceView(otherTexture.Get(), 1);
        }
    }

    if (ok)
    {
        debugDrawPass = std::make_unique<DebugDrawPass>(device, app->getDX12Module()->getDrawCommandQueue());
    }

    if (ok)
    {
        auto d3d12 = app->getDX12Module();
        sceneId = app->getSceneModule()
                     ->registerScene("Main Scene", d3d12->getWindowWidth(), d3d12->getWindowHeight());
        ok = sceneId != ModuleScenes::INVALID_SCENE_ID;
    }

    return ok;
}

void Assignment1::ImguiOptions()
{
    ImGui::SetNextWindowSize(ImVec2(250, 150), ImGuiCond_FirstUseEver);
    ImGui::Begin("Texture Options");
    ImGui::Checkbox("Show grid", &showGrid);
    ImGui::Checkbox("Show axis", &showAxis);
    ImGui::Combo("Sampler", &samplerType, "Linear/Wrap\0Point/Wrap\0Linear/Clamp\0Point/Clamp\0",
                 ModuleSampler::SampleTypes::MAX_SAMPLERS);
    ImGui::Combo("Texture", &selectedTexture, "Dog\0Wood(no mipmaps)\0", 2);
    ImGui::End();
}

void Assignment1::render()
{
    ImguiOptions();

    auto d3d12 = app->getDX12Module();
    auto descriptors = app->getShaderDescriptors();
    auto camera = app->getCamera();
    auto samplers = app->getSamplers();

    ModuleScenes* sceneModule = app->getSceneModule();
    SceneRenderTarget* scene = sceneModule->getScene(sceneId);

    ID3D12GraphicsCommandList* commandList = d3d12->getCommandList();

    commandList->Reset(d3d12->getCommandAllocator(), pso.Get());

    // ---- Scene mode render into and imgui window ----
    if (scene && scene->isValid())
    {
        const LONG width = static_cast<LONG>(scene->getWidth());
        const LONG height = static_cast<LONG>(scene->getHeight());

        Matrix model = Matrix::Identity;
        Matrix view = camera->getViewMatrix();
        // Use the scene target aspect instead of the window aspect so the image
        // displayed inside the Scene widget is not stretched.
        Matrix proj = Matrix::CreatePerspectiveFieldOfView(camera->getFov(), scene->getAspectRatio(),
                                                           camera->getNearPlane(), camera->getFarPlane());
        Matrix mvp = model * view * proj;

        scene->begin(commandList);

        D3D12_VIEWPORT viewport{
            .TopLeftX = 0.0, .TopLeftY = 0.0,
            .Width = static_cast<float>(width), .Height = static_cast<float>(height),
            .MinDepth = 0.0, .MaxDepth = 1.0
        };
        D3D12_RECT scissor{.left = 0, .top = 0, .right = width, .bottom = height};

        float clearColor[] = {0.2f, 0.2f, 0.2f, 1.0f};
        D3D12_CPU_DESCRIPTOR_HANDLE rt = scene->getRTV();
        D3D12_CPU_DESCRIPTOR_HANDLE ds = scene->getDSV();
        commandList->ClearDepthStencilView(ds, D3D12_CLEAR_FLAG_DEPTH | D3D12_CLEAR_FLAG_STENCIL, 1.0f, 0, 0, nullptr);
        commandList->RSSetViewports(1, &viewport);
        commandList->RSSetScissorRects(1, &scissor);
        commandList->OMSetRenderTargets(1, &rt, false, &ds);
        commandList->ClearRenderTargetView(rt, clearColor, 0, nullptr);
        commandList->SetGraphicsRootSignature(rootSignature.Get());
        commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST); // set the primitive topology
        commandList->IASetVertexBuffers(0, 1, &vertexBufferView);

        ID3D12DescriptorHeap* descriptorHeaps[] = {descriptors->getHeap().Get(), samplers->getHeap().Get()};
        commandList->SetDescriptorHeaps(2, descriptorHeaps);
        commandList->SetGraphicsRoot32BitConstants(0, sizeof(Matrix) / sizeof(UINT32), &mvp, 0);
        commandList->SetGraphicsRootDescriptorTable(1, shaderTable.getGPUHandle(selectedTexture));
        commandList->SetGraphicsRootDescriptorTable(2, samplers->GetGPUHandle(samplerType));

        commandList->DrawInstanced(6, 1, 0, 0);

        //debug draw
        if (showGrid)
            dd::xzSquareGrid(-10.0f, 10.0f, 0.0f, 1.0f, dd::colors::LightGray);
        if (showAxis)
        {
            Matrix aixisMat = Matrix(Vector3(1, 0, 0), Vector3(0, 1, 0), Vector3(-1.0f, -1.0f, 0));
            dd::axisTriad(ddConvert(aixisMat), 0.1f, 1.0f);
        }

        debugDrawPass->record(commandList, static_cast<uint32_t>(width), static_cast<uint32_t>(height), view, proj);

        scene->end(commandList);
    }
    // back to normal window render
    const LONG width = static_cast<LONG>(d3d12->getWindowWidth());
    const LONG height = static_cast<LONG>(d3d12->getWindowHeight());

    CD3DX12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
        d3d12->getBackBuffer(), D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
    commandList->ResourceBarrier(1, &barrier);

    D3D12_VIEWPORT viewport{
        .TopLeftX = 0.0, .TopLeftY = 0.0,
        .Width = static_cast<float>(width), .Height = static_cast<float>(height),
        .MinDepth = 0.0, .MaxDepth = 1.0
    };
    D3D12_RECT scissor{.left = 0, .top = 0, .right = width, .bottom = height};

    float clearColor[] = {0.1f, 0.1f, 0.1f, 1.0f};
    D3D12_CPU_DESCRIPTOR_HANDLE rt = d3d12->getRenderTargetDescriptor();
    commandList->RSSetViewports(1, &viewport);
    commandList->RSSetScissorRects(1, &scissor);
    commandList->OMSetRenderTargets(1, &rt, false, nullptr);
    commandList->ClearRenderTargetView(rt, clearColor, 0, nullptr);

    app->getDX12Module()->getImGUI()->record(commandList);

    //end
    barrier = CD3DX12_RESOURCE_BARRIER::Transition(d3d12->getBackBuffer(), D3D12_RESOURCE_STATE_RENDER_TARGET,
                                                   D3D12_RESOURCE_STATE_PRESENT);
    commandList->ResourceBarrier(1, &barrier);

    if (SUCCEEDED(commandList->Close()))
    {
        ID3D12CommandList* commandLists[] = {commandList};
        d3d12->getDrawCommandQueue()->ExecuteCommandLists(UINT(std::size(commandLists)), commandLists);
    }
}

void Assignment1::update()
{
    bool f_pressed = Keyboard::Get().GetState().F;

    if (f_pressed)
    {
        auto camera = app->getCamera();
        camera->moveAt(Vector3(0, 5.0f, 5.0f));
    }
}
