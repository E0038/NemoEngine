#include "Globals.h"
#include "ImGuiPass.h"

#include "Application.h"

#include <dxgi1_6.h>
#include <stdio.h>

#include "imgui.h"
#include "backends/imgui_impl_win32.h"
#include "backends/imgui_impl_dx12.h"
#include "dx12/ModuleD3D12.h"

ImGuiPass::ImGuiPass(ID3D12Device2* device, HWND hWnd, D3D12_CPU_DESCRIPTOR_HANDLE cpuTextHandle,
                     D3D12_GPU_DESCRIPTOR_HANDLE gpuTextHandle)
{
    // It's not optimal but makes ImGuiPass independent from ModuleDescriptor slides
    D3D12_DESCRIPTOR_HEAP_DESC heapDesc = {};
    heapDesc.NumDescriptors = MAX_TEXTURES;
    heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;

    if (!cpuTextHandle.ptr || !gpuTextHandle.ptr)
    {
        device->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&heap));
        heap->SetName(L"ImGui Descriptor Heap");

        // this->device = device;
        heapCpuStart = heap->GetCPUDescriptorHandleForHeapStart();
        heapGpuStart = heap->GetGPUDescriptorHandleForHeapStart();
        descriptorSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

        // Slot 0 is kept for the font atlas (legacy single SRV mode).
        cpuTextHandle = CD3DX12_CPU_DESCRIPTOR_HANDLE(heapCpuStart, FONT_TEXTURE_SLOT, descriptorSize);
        gpuTextHandle = CD3DX12_GPU_DESCRIPTOR_HANDLE(heapGpuStart, FONT_TEXTURE_SLOT, descriptorSize);
    }

    if (heap)
    {
        // Reserve slot 0 for the font atlas; the other slots are pooled.
        const UINT fontSlotHandle = slotHandles.allocHandle();
        IM_ASSERT(fontSlotHandle != 0 && slotHandles.indexFromHandle(fontSlotHandle) == FONT_TEXTURE_SLOT);
        (void)fontSlotHandle;
    }

    // Setup Dear ImGui context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad | ImGuiConfigFlags_DockingEnable; // Enable Keyboard Controls

    // Setup Dear ImGui style
    ImGui::StyleColorsDark();
    //ImGui::StyleColorsLight();

    // Setup Platform/Renderer backends
    ImGui_ImplWin32_Init(hWnd);
    ImGui_ImplDX12_InitInfo init_info;
    init_info = {};
    init_info.Device = device;
    init_info.NumFramesInFlight = FRAMES_IN_FLIGHT;
    init_info.RTVFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
    init_info.LegacySingleSrvCpuDescriptor = cpuTextHandle;
    init_info.LegacySingleSrvGpuDescriptor = gpuTextHandle;
    init_info.CommandQueue = app->getDX12Module()->getCommandQueue();

    // new version way
    ImGui_ImplDX12_Init(&init_info);

    FILE* fp = fopen(R"(c:\Windows\Fonts\segoeui.ttf)", "r");
    if (fp)
    {
        fclose(fp);
        io.Fonts->AddFontFromFileTTF(R"(c:\Windows\Fonts\segoeui.ttf)", 18.0f);
    }
    else
    {
        io.Fonts->AddFontDefault();
    }

    io.Fonts->Build();
}

ImGuiPass::~ImGuiPass()
{
    ImGui_ImplDX12_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
}


void ImGuiPass::startFrame()
{
    if (ModuleD3D12* d3d12 = app->getDX12Module())
        slotHandles.collectGarbage(d3d12->getLastCompletedFrame());

    // imgui new frame
    ImGui_ImplDX12_NewFrame();
    ImGui_ImplWin32_NewFrame();

    ImGui::NewFrame();

    app->getUI()->startUIComponents();
}

void ImGuiPass::record(ID3D12GraphicsCommandList* commandList) const
{
    BEGIN_EVENT(commandList, "ImGui Pass");

    ImGui::Render();

    // It's not optimal but makes ImGuiPass independent from ModuleDescriptor slides

    if (heap)
    {
        ID3D12DescriptorHeap* descriptorHeaps[] = {heap.Get()};
        commandList->SetDescriptorHeaps(1, descriptorHeaps);
    }

    ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), commandList);

    END_EVENT(commandList);
}

UINT ImGuiPass::allocTextureSlot()
{
    IM_ASSERT(heap && "ImGuiPass needs to own its descriptor heap to allocate texture slots");
    if (!heap)
        return 0;

    const UINT slotHandle = slotHandles.allocHandle();
    if (slotHandle)
        IM_ASSERT(slotHandles.indexFromHandle(slotHandle) != FONT_TEXTURE_SLOT);
    return slotHandle;
}

void ImGuiPass::releaseTextureSlot(UINT slotHandle)
{
    if (!slotHandle)
        return;

    IM_ASSERT(slotHandles.validHandle(slotHandle));
    if (slotHandles.validHandle(slotHandle))
        slotHandles.deferRelease(slotHandle, app->getDX12Module()->getFrameIdx());
}

void ImGuiPass::updateTextureSRV(UINT slotHandle, ID3D12Resource* resource, DXGI_FORMAT format)
{
    assert(heap && "ImGuiPass needs to own its descriptor heap to create texture SRVs");
    if (!heap)
        return;

    IM_ASSERT(slotHandles.validHandle(slotHandle));
    if (!slotHandles.validHandle(slotHandle))
        return;

    const UINT slot = slotHandles.indexFromHandle(slotHandle);
    IM_ASSERT(slot < MAX_TEXTURES);

    D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
    srvDesc.Format = format;
    srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srvDesc.Texture2D.MipLevels = 1;

    app->getDX12Module()->getDevice()->CreateShaderResourceView(
        resource,
        &srvDesc,
        CD3DX12_CPU_DESCRIPTOR_HANDLE(heapCpuStart, slot, descriptorSize));
}

D3D12_GPU_DESCRIPTOR_HANDLE ImGuiPass::getTextureSRV(UINT slotHandle) const
{
    IM_ASSERT(heap && "ImGuiPass needs to own its descriptor heap to return texture SRVs");
    if (!heap)
        return {};

    IM_ASSERT(slotHandles.validHandle(slotHandle));
    if (!slotHandles.validHandle(slotHandle))
        return {};

    const UINT slot = slotHandles.indexFromHandle(slotHandle);
    IM_ASSERT(slot < MAX_TEXTURES);
    return CD3DX12_GPU_DESCRIPTOR_HANDLE(heapGpuStart, slot, descriptorSize);
}
