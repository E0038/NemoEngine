#include "Globals.h"
#include "ModelViewerScene.h"

#include <shobjidl.h>
#include <filesystem>

#include "Application.h"
#include "core/Mesh.h"
#include "core/Model.h"
#include "dx12/ModuleCamera.h"
#include "dx12/ModuleD3D12.h"
#include "dx12/ModuleSampler.h"
#include "dx12/ModuleShaderDescriptors.h"
#include "dx12/debug/DebugDrawPass.h"
#include "dx12/util/ReadData.h"
#include "imgui.h"
#include "imgui/ModuleUI.h"



void ModelViewerScene::drawUI()
{
    processFinishedModelLoad();
    processPickedPath();

    ImGui::Begin("Model Pick");

    if (ImGui::Button("Load Model..."))
        requestPick();

    bool pickActive;
    {
        std::lock_guard lock(filePickerMutex);
        pickActive = pickInProgress;
    }

    if (pickActive)
        ModuleUI::DrawLoadingIndicator("Opening file picker...");
    else if (modelLoading)
        ModuleUI::DrawLoadingIndicator(loadingModelName.c_str());
    else if (Model* selected = getModelSelected())
        ImGui::Text("Selected: %s", selected->getName().c_str());
    else
        ImGui::TextDisabled("No model loaded");

    ImGui::End();
}

void ModelViewerScene::requestPick()
{
    std::lock_guard lock(filePickerMutex);
    if (pickInProgress || modelLoading)
        return;

    // The previous picker already signalled completion, so joining is quick.
    if (pickerThread.joinable())
        pickerThread.join();

    pickInProgress = true;
    pickerThread = std::jthread([this] { pickOnWorker(); });
}

void ModelViewerScene::pickOnWorker()
{
    //ms docs : https://learn.microsoft.com/en-us/windows/win32/learnwin32/example--the-open-dialog-box
    //
    // The file dialog needs an STA COM apartment. It runs on this worker
    // thread so the main thread never blocks inside a modal message loop.
    const HRESULT comResult = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    ComPtr<IFileOpenDialog> dialog;
    bool ck = SUCCEEDED(comResult);

    ck = ck && SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)));

    if (ck)
    {
        const COMDLG_FILTERSPEC filters[] = {
            {L"glTF models", L"*.gltf"},
            // {L"All files", L"*.*"}
            // for now, I remove the glb support because i not sure about glb load image implementation
        };
        ck = ck && SUCCEEDED(dialog->SetFileTypes(1, filters));
        ck = ck && SUCCEEDED(dialog->SetTitle(L"Select a model to load"));
        ck = ck && SUCCEEDED(dialog->Show(app->getWIN32WindowHandler()));

        if (ck){
            ComPtr<IShellItem> item;
            PWSTR path = nullptr;
            ck  = SUCCEEDED(dialog->GetResult(&item)) &&  SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path));
            if (ck){
                std::lock_guard lock(filePickerMutex);
                pickedPath = std::filesystem::path(path).string();
                CoTaskMemFree(path);
            }
        }
        CoUninitialize();
    }

    std::lock_guard lock(filePickerMutex);
    pickInProgress = false;
}

void ModelViewerScene::processPickedPath()
{
    std::optional<std::string> path;
    {
        std::lock_guard lock(filePickerMutex);
        path = std::move(pickedPath);
        pickedPath.reset();
    }

    if (path)
        loadModelAsync(*path);
}

void ModelViewerScene::loadModelAsync(const std::string& path)
{
    loadingModelName = std::filesystem::path(path).filename().string();
    modelLoading = true;

    modelLoadFuture = std::async(std::launch::async, [path]() -> std::unique_ptr<Model>
    {

        std::unique_ptr<Model> model;
        try
        {
            model = std::make_unique<Model>();
            if (!model->load(path.c_str()))
                model.reset();
        }
        catch (...)
        {
            model.reset();
        }

        return model;
    });
}

void ModelViewerScene::processFinishedModelLoad()
{
    if (!modelLoading || modelLoadFuture.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        return;

    std::unique_ptr<Model> model;
    try
    {
        model = modelLoadFuture.get();
    }
    catch (...)
    {
        model.reset();
    }
    modelLoading = false;

    if (model)
    {
        models.push_back(model.release());
        setSelectedModel(models.back());
    }
    else
    {
        LOG("Error loading model '%s'", loadingModelName.c_str());
    }
    loadingModelName.clear();
}

bool ModelViewerScene::createRootSignature(D3D12_GRAPHICS_PIPELINE_STATE_DESC& psoDesc)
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

bool ModelViewerScene::createPipelineState(D3D12_GRAPHICS_PIPELINE_STATE_DESC& psoDesc)
{
    auto device = app->getDX12Module()->getDevice();
    // Ex4VS only consumes POSITION and TEXCOORD. The offsets have to match
    // Mesh::Vertex exactly.
    D3D12_INPUT_ELEMENT_DESC layout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {
            "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(Mesh::Vertex, texCoord0),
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
    psoDesc.RasterizerState.FrontCounterClockwise = TRUE; // glTF front faces are counter-clockwise
    psoDesc.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
    psoDesc.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
    psoDesc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
    // psoDesc.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
    psoDesc.NumRenderTargets = 1;
    return SUCCEEDED(device->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&pso)));
}

bool ModelViewerScene::init()
{
    auto dx12 = app->getDX12Module();
    D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc;
    bool ok = true;

    // ok = ok && loadLights();
    ok = ok && createRootSignature(psoDesc);
    ok = ok && createPipelineState(psoDesc);

    if (ok)
    {
        ok = renderTarget.create(dx12->getDevice(), dx12->getImGUI(), dx12->getWindowWidth(), dx12->getWindowHeight());
    }
    return ok;
}

void ModelViewerScene::render(ID3D12GraphicsCommandList* commandList)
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

        if (!models.empty())
        {
            for (Model* model : models)
            {
                const Matrix modelTransform = model->getTransform();
                for (const Model::MeshInstance& instance : model->getMeshInstances())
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

bool ModelViewerScene::destroy()
{
    // Join the workers first: the file dialog must be closed and the model
    // load finished before the scene resources are released.
    if (pickerThread.joinable())
        pickerThread.join();
    if (modelLoadFuture.valid())
        modelLoadFuture.wait();
    pickInProgress = false;
    modelLoading = false;

    renderTarget.destroy();

    for (Model* model : models)
    {
        model->destroy();
        delete model;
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
