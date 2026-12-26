#include "Window.h"
#include <d3d12.h>
#include <dxgi1_4.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <filesystem>
#include <string>
using Microsoft::WRL::ComPtr;

void check(HRESULT hr) {
    if (FAILED(hr)) throw std::runtime_error("DirectX error " + std::to_string(hr));
}

ComPtr<ID3DBlob> compile(const char* entry, const char* profile) {
    ComPtr<ID3DBlob> code, errors;
    wchar_t path[MAX_PATH]{};
    GetModuleFileName(nullptr, path, MAX_PATH);
    auto file = std::filesystem::path(path).parent_path() / "cube.hlsl";
    HRESULT hr = D3DCompileFromFile(file.c_str(), nullptr, nullptr, entry, profile,
                                    0, 0, &code, &errors);
    if (FAILED(hr) && errors) throw std::runtime_error((char*)errors->GetBufferPointer());
    check(hr);
    return code;
}

class Renderer {
    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<IDXGISwapChain3> swap;
    ComPtr<ID3D12DescriptorHeap> heap;
    ComPtr<ID3D12Resource> targets[2], vertices, constants;
    D3D12_CPU_DESCRIPTOR_HANDLE rtv[2]{};
    D3D12_VERTEX_BUFFER_VIEW view{};
    ComPtr<ID3D12RootSignature> root;
    ComPtr<ID3D12PipelineState> pso;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> list;
    ComPtr<ID3D12Fence> fence;
    UINT64 frame = 0;
    const DXGI_FORMAT format = DXGI_FORMAT_R8G8B8A8_UNORM;

    void createSwapChain(HWND hwnd) {
        ComPtr<IDXGIFactory4> factory;
        check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
        DXGI_SWAP_CHAIN_DESC1 desc{};
        desc.Width = Width;
        desc.Height = Height;
        desc.Format = format;
        desc.SampleDesc.Count = 1;
        desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        desc.BufferCount = 2;
        desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        ComPtr<IDXGISwapChain1> chain;
        check(factory->CreateSwapChainForHwnd(queue.Get(), hwnd, &desc, nullptr, nullptr, &chain));
        check(chain.As(&swap));
        factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);

        // RTV указывает, в какое изображение будем рисовать.
        D3D12_DESCRIPTOR_HEAP_DESC h{};
        h.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
        h.NumDescriptors = 2;
        check(device->CreateDescriptorHeap(&h, IID_PPV_ARGS(&heap)));
        for (int i = 0; i < 2; i++) {
            check(swap->GetBuffer(i, IID_PPV_ARGS(&targets[i])));
            rtv[i] = heap->GetCPUDescriptorHandleForHeapStart();
            rtv[i].ptr += i * device->GetDescriptorHandleIncrementSize(h.Type);
            device->CreateRenderTargetView(targets[i].Get(), nullptr, rtv[i]);
        }
    }

    // Для небольшого куба достаточно памяти с доступом на запись с CPU.
    ComPtr<ID3D12Resource> buffer(UINT bytes) {
        D3D12_HEAP_PROPERTIES props{};
        props.Type = D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC d{};
        d.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        d.Width = bytes;
        d.Height = d.DepthOrArraySize = d.MipLevels = d.SampleDesc.Count = 1;
        d.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        ComPtr<ID3D12Resource> result;
        check(device->CreateCommittedResource(&props, D3D12_HEAP_FLAG_NONE, &d,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&result)));
        return result;
    }

    void upload(ID3D12Resource* dest, const void* src, UINT bytes) {
        void* ptr;
        D3D12_RANGE read{0,0};
        check(dest->Map(0, &read, &ptr));
        memcpy(ptr, src, bytes);
        dest->Unmap(0, nullptr);
    }

    void createPipeline() {
        // Один параметр корневой сигнатуры соответствует b0 в шейдере.
        D3D12_ROOT_PARAMETER param{};
        param.ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
        param.Descriptor.ShaderRegister = 0;
        param.ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
        D3D12_ROOT_SIGNATURE_DESC desc{};
        desc.NumParameters = 1;
        desc.pParameters = &param;
        desc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
        ComPtr<ID3DBlob> bytes;
        check(D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &bytes, nullptr));
        check(device->CreateRootSignature(0, bytes->GetBufferPointer(), bytes->GetBufferSize(),
                                         IID_PPV_ARGS(&root)));

        auto vs = compile("VS", "vs_5_0");
        auto ps = compile("PS", "ps_5_0");
        D3D12_INPUT_ELEMENT_DESC layout[] = {
            {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0},
            {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0}
        };
        D3D12_GRAPHICS_PIPELINE_STATE_DESC p{};
        p.pRootSignature = root.Get();
        p.VS = {vs->GetBufferPointer(), vs->GetBufferSize()};
        p.PS = {ps->GetBufferPointer(), ps->GetBufferSize()};
        p.InputLayout = {layout,2};
        p.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
        p.RasterizerState.CullMode = D3D12_CULL_MODE_BACK;
        p.RasterizerState.DepthClipEnable = TRUE;
        p.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
        p.SampleMask = UINT_MAX;
        p.SampleDesc.Count = 1;
        p.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        p.NumRenderTargets = 1;
        p.RTVFormats[0] = format;
        check(device->CreateGraphicsPipelineState(&p, IID_PPV_ARGS(&pso)));
    }

public:
    Renderer(HWND hwnd) {
        check(D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&device)));
        D3D12_COMMAND_QUEUE_DESC q{};
        check(device->CreateCommandQueue(&q, IID_PPV_ARGS(&queue)));
        createSwapChain(hwnd);
        createPipeline();
        auto cube = makeCube();
        UINT size = UINT(cube.size() * sizeof(Vertex));
        vertices = buffer(size);
        upload(vertices.Get(), cube.data(), size);
        view = {vertices->GetGPUVirtualAddress(), size, sizeof(Vertex)};
        constants = buffer(256);
        check(device->CreateCommandAllocator(q.Type, IID_PPV_ARGS(&allocator)));
        check(device->CreateCommandList(0,q.Type,allocator.Get(),nullptr,IID_PPV_ARGS(&list)));
        check(list->Close());
        check(device->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)));
    }

    void draw(const Scene& scene) {
        upload(constants.Get(), &scene.data, sizeof(Constants));
        check(allocator->Reset());
        check(list->Reset(allocator.Get(), pso.Get()));
        UINT i = swap->GetCurrentBackBufferIndex();

        D3D12_RESOURCE_BARRIER barrier{};
        barrier.Transition.pResource = targets[i].Get();
        barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
        barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
        list->ResourceBarrier(1,&barrier);
        list->OMSetRenderTargets(1,&rtv[i],FALSE,nullptr);
        float bg[] = {0.055f,0.09f,0.16f,1};
        list->ClearRenderTargetView(rtv[i],bg,0,nullptr);

        D3D12_VIEWPORT viewport{0,0,Width,Height,0,1};
        D3D12_RECT rect{0,0,Width,Height};
        list->RSSetViewports(1,&viewport);
        list->RSSetScissorRects(1,&rect);
        list->SetGraphicsRootSignature(root.Get());
        list->SetGraphicsRootConstantBufferView(0,constants->GetGPUVirtualAddress());
        list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        list->IASetVertexBuffers(0,1,&view);
        if (!scene.clearOnly) list->DrawInstanced(36,1,0,0);

        std::swap(barrier.Transition.StateBefore, barrier.Transition.StateAfter);
        list->ResourceBarrier(1,&barrier);
        check(list->Close());
        ID3D12CommandList* commands[] = {list.Get()};
        queue->ExecuteCommandLists(1,commands);
        check(swap->Present(1,0));
        // Ждём завершения кадра перед повторной записью в буферы.
        check(queue->Signal(fence.Get(),++frame));
        check(fence->SetEventOnCompletion(frame,nullptr));
        check(device->GetDeviceRemovedReason());
    }
};

int WINAPI WinMain(HINSTANCE,HINSTANCE,LPSTR args,int) {
    try {
        Window window;
        Renderer renderer(window.handle);
        Timer timer;
        Scene scene;
        bool test = std::string(args) == "--test";
        int frames = 0;
        while (window.poll()) {
            if (IsIconic(window.handle)) { Sleep(40); timer.tick(); continue; }
            scene.update(window.input,timer.tick());
            renderer.draw(scene);
            if (test && ++frames == 12) return 0;
            if (test && frames == 6) PostMessage(window.handle,WM_KEYDOWN,'C',0);
            if (test && frames == 7 && !scene.clearOnly) return 2;
        }
    } catch (const std::exception& e) {
        if (std::string(args) == "--test") {
            fprintf(stderr,"%s\n",e.what());
        } else MessageBoxA(nullptr,e.what(),"Lab 4",MB_ICONERROR);
        return 1;
    }
    return 0;
}
