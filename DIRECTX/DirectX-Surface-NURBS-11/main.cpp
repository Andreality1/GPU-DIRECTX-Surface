#define WIN32_LEAN_AND_MEAN
#define UNICODE
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <vector>
#include <cmath>
#include "C:\Users\Elity\Downloads\ShaderEntity\DIRECTX\ShaderShaderUnit-2\DirectXMath\DirectXMath.h"

using namespace DirectX;

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")

extern "C" {
    __declspec(dllexport) DWORD NvOptimusEnablement = 0x00000001;
    __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

struct ShaderUnit {
    ID3D11VertexShader* vs = nullptr;
    ID3D11HullShader* hs = nullptr;
    ID3D11DomainShader* ds = nullptr;
    ID3D11PixelShader* ps = nullptr;
    UINT vertexCount = 0;
    D3D11_PRIMITIVE_TOPOLOGY topology;

    void Release() {
        if (vs) vs->Release();
        if (hs) hs->Release();
        if (ds) ds->Release();
        if (ps) ps->Release();
    }
};

struct ShaderData { 
    XMFLOAT4X4 viewProj; 
    float u_time; 
    float padding[3]; 
};

struct Vertex3D {
    XMFLOAT3 pos;
};

// Globals
ID3D11Device* g_device = nullptr;
ID3D11DeviceContext* g_context = nullptr;
IDXGISwapChain* g_swapChain = nullptr;
ID3D11RenderTargetView* g_renderTargetView = nullptr;
ID3D11Buffer* g_constantBuffer = nullptr;
ID3D11Texture2D* g_depthBuffer = nullptr;
ID3D11DepthStencilView* g_depthView = nullptr;
ID3D11RasterizerState* g_rasterState = nullptr;
std::vector<ShaderUnit> g_units;

// Control Point Spheres Resources
ID3D11VertexShader* g_cpVS = nullptr;
ID3D11PixelShader* g_cpPS = nullptr;
ID3D11InputLayout* g_cpInputLayout = nullptr;
ID3D11Buffer* g_sphereVertexBuffer = nullptr;
ID3D11Buffer* g_sphereIndexBuffer = nullptr;
UINT g_sphereIndexCount = 0;

// Control Point Lattice Lines Resources
ID3D11VertexShader* g_lineVS = nullptr;
ID3D11PixelShader* g_linePS = nullptr;
ID3D11InputLayout* g_lineInputLayout = nullptr;
ID3D11Buffer* g_lineVertexBuffer = nullptr;
ID3D11Buffer* g_lineIndexBuffer = nullptr;
UINT g_lineIndexCount = 0;

// Camera State
XMFLOAT3 g_camPos = { 4.0f, 3.0f, -6.0f };
float g_yaw = 0.0f;   
float g_pitch = 0.3f; 
float g_camSpeed = 3.0f;
float g_mouseSens = 0.002f;

HRESULT LoadShaderFile(const wchar_t* path, char** outData, size_t* outSize) {
    HANDLE hFile = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) return E_FAIL; 
    DWORD size = GetFileSize(hFile, NULL);
    *outData = (char*)malloc(size + 1);
    ReadFile(hFile, *outData, size, NULL, NULL);
    (*outData)[size] = '\0'; *outSize = (size_t)size;
    CloseHandle(hFile);
    return S_OK;
}

void HandleCompileError(ID3DBlob* errorBlob, const wchar_t* shaderPath) {
    if (errorBlob) {
        const char* compileErrors = (const char*)errorBlob->GetBufferPointer();
        OutputDebugStringA(compileErrors);
        int size_needed = MultiByteToWideChar(CP_UTF8, 0, compileErrors, -1, NULL, 0);
        std::vector<wchar_t> wstr(size_needed);
        MultiByteToWideChar(CP_UTF8, 0, compileErrors, -1, &wstr[0], size_needed);
        MessageBoxW(NULL, &wstr[0], shaderPath, MB_OK | MB_ICONERROR);
        errorBlob->Release();
    }
}

void CreateSphereMesh(float radius, UINT slices, UINT stacks) {
    std::vector<Vertex3D> vertices;
    std::vector<UINT> indices;
    for (UINT i = 0; i <= stacks; ++i) {
        float phi = XM_PI * (float)i / stacks;
        float sinPhi = sinf(phi); float cosPhi = cosf(phi);
        for (UINT j = 0; j <= slices; ++j) {
            float theta = XM_2PI * (float)j / slices;
            Vertex3D v;
            v.pos.x = radius * sinPhi * cosf(theta);
            v.pos.y = radius * cosPhi;
            v.pos.z = radius * sinPhi * sinf(theta);
            vertices.push_back(v);
        }
    }
    for (UINT i = 0; i < stacks; ++i) {
        for (UINT j = 0; j < slices; ++j) {
            UINT row1 = i * (slices + 1); UINT row2 = (i + 1) * (slices + 1);
            indices.push_back(row1 + j); indices.push_back(row2 + j); indices.push_back(row1 + j + 1);
            indices.push_back(row1 + j + 1); indices.push_back(row2 + j); indices.push_back(row2 + j + 1);
        }
    }
    g_sphereIndexCount = (UINT)indices.size();
    D3D11_BUFFER_DESC vbd = { (UINT)(vertices.size() * sizeof(Vertex3D)), D3D11_USAGE_DEFAULT, D3D11_BIND_VERTEX_BUFFER, 0, 0, 0 };
    D3D11_SUBRESOURCE_DATA vinit = { vertices.data() };
    g_device->CreateBuffer(&vbd, &vinit, &g_sphereVertexBuffer);
    D3D11_BUFFER_DESC ibd = { (UINT)(indices.size() * sizeof(UINT)), D3D11_USAGE_DEFAULT, D3D11_BIND_INDEX_BUFFER, 0, 0, 0 };
    D3D11_SUBRESOURCE_DATA iinit = { indices.data() };
    g_device->CreateBuffer(&ibd, &iinit, &g_sphereIndexBuffer);
}

void CreateLineMesh() {
    std::vector<Vertex3D> vertices = {
        { {-0.015f, -0.015f, 0.0f} }, { { 0.015f, -0.015f, 0.0f} },
        { { 0.015f,  0.015f, 0.0f} }, { {-0.015f,  0.015f, 0.0f} },
        { {-0.015f, -0.015f, 1.0f} }, { { 0.015f, -0.015f, 1.0f} },
        { { 0.015f,  0.015f, 1.0f} }, { {-0.015f,  0.015f, 1.0f} }
    };
    std::vector<UINT> indices = {
        0,1,2, 2,3,0, 4,6,5, 6,4,7, 0,4,1, 1,4,5,
        1,5,2, 2,5,6, 2,6,3, 3,6,7, 3,7,0, 0,7,4
    };
    g_lineIndexCount = (UINT)indices.size();
    D3D11_BUFFER_DESC vbd = { (UINT)(vertices.size() * sizeof(Vertex3D)), D3D11_USAGE_DEFAULT, D3D11_BIND_VERTEX_BUFFER, 0, 0, 0 };
    D3D11_SUBRESOURCE_DATA vinit = { vertices.data() };
    g_device->CreateBuffer(&vbd, &vinit, &g_lineVertexBuffer);
    D3D11_BUFFER_DESC ibd = { (UINT)(indices.size() * sizeof(UINT)), D3D11_USAGE_DEFAULT, D3D11_BIND_INDEX_BUFFER, 0, 0, 0 };
    D3D11_SUBRESOURCE_DATA iinit = { indices.data() };
    g_device->CreateBuffer(&ibd, &iinit, &g_lineIndexBuffer);
}

void CreateUnit(const wchar_t* vsPath, const wchar_t* hsPath, const wchar_t* dsPath, const wchar_t* psPath, UINT vCount, D3D11_PRIMITIVE_TOPOLOGY topo) {
    ShaderUnit unit; unit.vertexCount = vCount; unit.topology = topo;
    ID3DBlob *vsBlob = nullptr, *hsBlob = nullptr, *dsBlob = nullptr, *psBlob = nullptr, *err = nullptr;
    char* data = nullptr; size_t size = 0;

    if (SUCCEEDED(LoadShaderFile(vsPath, &data, &size))) {
        D3DCompile(data, size, NULL, NULL, NULL, "main", "vs_5_0", 0, 0, &vsBlob, &err);
        if (vsBlob) { g_device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), NULL, &unit.vs); vsBlob->Release(); }
        free(data);
    }
    if (SUCCEEDED(LoadShaderFile(hsPath, &data, &size))) {
        D3DCompile(data, size, NULL, NULL, NULL, "main", "hs_5_0", 0, 0, &hsBlob, &err);
        if (hsBlob) { g_device->CreateHullShader(hsBlob->GetBufferPointer(), hsBlob->GetBufferSize(), NULL, &unit.hs); hsBlob->Release(); }
        free(data);
    }
    if (SUCCEEDED(LoadShaderFile(dsPath, &data, &size))) {
        D3DCompile(data, size, NULL, NULL, NULL, "main", "ds_5_0", 0, 0, &dsBlob, &err);
        if (dsBlob) { g_device->CreateDomainShader(dsBlob->GetBufferPointer(), dsBlob->GetBufferSize(), NULL, &unit.ds); dsBlob->Release(); }
        free(data);
    }
    if (SUCCEEDED(LoadShaderFile(psPath, &data, &size))) {
        D3DCompile(data, size, NULL, NULL, NULL, "main", "ps_5_0", 0, 0, &psBlob, &err);
        if (psBlob) { g_device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), NULL, &unit.ps); psBlob->Release(); }
        free(data);
    }
    g_units.push_back(unit);
}

void BuildControlPointVisualizers() {
    ID3DBlob *vsBlob = nullptr, *psBlob = nullptr, *err = nullptr;
    char* data = nullptr; size_t size = 0;
    D3D11_INPUT_ELEMENT_DESC ied[] = { { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 } };

    // Spheres
    if (SUCCEEDED(LoadShaderFile(L"controlPointVS.hlsl", &data, &size))) {
        D3DCompile(data, size, NULL, NULL, NULL, "main", "vs_5_0", 0, 0, &vsBlob, &err);
        if (vsBlob) {
            g_device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), NULL, &g_cpVS);
            g_device->CreateInputLayout(ied, 1, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &g_cpInputLayout);
            vsBlob->Release();
        }
        free(data);
    }
    if (SUCCEEDED(LoadShaderFile(L"controlPointPS.hlsl", &data, &size))) {
        D3DCompile(data, size, NULL, NULL, NULL, "main", "ps_5_0", 0, 0, &psBlob, &err);
        if (psBlob) { g_device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), NULL, &g_cpPS); psBlob->Release(); }
        free(data);
    }

    // Lines
    if (SUCCEEDED(LoadShaderFile(L"controlPointLineVS.hlsl", &data, &size))) {
        D3DCompile(data, size, NULL, NULL, NULL, "main", "vs_5_0", 0, 0, &vsBlob, &err);
        if (vsBlob) {
            g_device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), NULL, &g_lineVS);
            g_device->CreateInputLayout(ied, 1, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &g_lineInputLayout);
            vsBlob->Release();
        }
        free(data);
    }
    if (SUCCEEDED(LoadShaderFile(L"controlPointLinePS.hlsl", &data, &size))) {
        D3DCompile(data, size, NULL, NULL, NULL, "main", "ps_5_0", 0, 0, &psBlob, &err);
        if (psBlob) { g_device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), NULL, &g_linePS); psBlob->Release(); }
        free(data);
    }

    CreateSphereMesh(0.08f, 12, 12);
    CreateLineMesh();
}

LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show) {
    WNDCLASSW wc = {0}; wc.lpfnWndProc = WndProc; wc.hInstance = inst; wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.lpszClassName = L"DX11_3D_FPS";
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowExW(0, L"DX11_3D_FPS", L"3D Rational Patch Workspace", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 1280, 720, 0, 0, inst, 0);

    DXGI_SWAP_CHAIN_DESC sd = {0};
    sd.BufferCount = 1; sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1; sd.Windowed = TRUE;

    D3D11CreateDeviceAndSwapChain(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, NULL, 0, D3D11_SDK_VERSION, &sd, &g_swapChain, &g_device, NULL, &g_context);

    ID3D11Texture2D* bb; g_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb);
    g_device->CreateRenderTargetView(bb, NULL, &g_renderTargetView); bb->Release();

    D3D11_TEXTURE2D_DESC dbd = {1280, 720, 1, 1, DXGI_FORMAT_D24_UNORM_S8_UINT, {1,0}, D3D11_USAGE_DEFAULT, D3D11_BIND_DEPTH_STENCIL, 0, 0};
    g_device->CreateTexture2D(&dbd, NULL, &g_depthBuffer); g_device->CreateDepthStencilView(g_depthBuffer, NULL, &g_depthView);

    D3D11_RASTERIZER_DESC rd = {}; rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; 
    g_device->CreateRasterizerState(&rd, &g_rasterState); g_context->RSSetState(g_rasterState);

    D3D11_BUFFER_DESC bd = { sizeof(ShaderData), D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER, 0, 0, 0 };
    g_device->CreateBuffer(&bd, NULL, &g_constantBuffer);
    
    CreateUnit(L"vs3.hlsl", L"hs3.hlsl", L"ds3.hlsl", L"pixel3.hlsl", 16, D3D11_PRIMITIVE_TOPOLOGY_16_CONTROL_POINT_PATCHLIST);
    BuildControlPointVisualizers();

    ShowCursor(FALSE);
    POINT lastMouse; GetCursorPos(&lastMouse);
    MSG msg = {0}; LARGE_INTEGER freq, start; QueryPerformanceFrequency(&freq); QueryPerformanceCounter(&start);

    while (msg.message != WM_QUIT) {
        if (PeekMessage(&msg, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessage(&msg); }
        else {
            LARGE_INTEGER now; QueryPerformanceCounter(&now);
            float t = (float)(now.QuadPart - start.QuadPart) / freq.QuadPart;
            float dt = 0.016f;

            POINT currentMouse; GetCursorPos(&currentMouse);
            g_yaw += (currentMouse.x - lastMouse.x) * g_mouseSens;
            g_pitch += (currentMouse.y - lastMouse.y) * g_mouseSens;
            if (g_pitch > 1.5f) g_pitch = 1.5f; if (g_pitch < -1.5f) g_pitch = -1.5f;

            RECT wr; GetWindowRect(hwnd, &wr);
            int cx = wr.left + (wr.right - wr.left) / 2; int cy = wr.top + (wr.bottom - wr.top) / 2;
            SetCursorPos(cx, cy); lastMouse = { cx, cy };

            XMMATRIX rot = XMMatrixRotationRollPitchYaw(g_pitch, g_yaw, 0);
            XMVECTOR fwd = XMVector3TransformCoord(XMVectorSet(0, 0, 1, 0), rot);
            XMVECTOR rgt = XMVector3TransformCoord(XMVectorSet(1, 0, 0, 0), rot);
            XMVECTOR pos = XMLoadFloat3(&g_camPos);

            if (GetAsyncKeyState('W') & 0x8000) pos = XMVectorAdd(pos, XMVectorScale(fwd, g_camSpeed * dt));
            if (GetAsyncKeyState('S') & 0x8000) pos = XMVectorSubtract(pos, XMVectorScale(fwd, g_camSpeed * dt));
            if (GetAsyncKeyState('A') & 0x8000) pos = XMVectorSubtract(pos, XMVectorScale(rgt, g_camSpeed * dt));
            if (GetAsyncKeyState('D') & 0x8000) pos = XMVectorAdd(pos, XMVectorScale(rgt, g_camSpeed * dt));
            XMStoreFloat3(&g_camPos, pos);

            XMMATRIX view = XMMatrixLookAtLH(pos, XMVectorAdd(pos, fwd), XMVectorSet(0, 1, 0, 0));
            RECT rc; GetClientRect(hwnd, &rc);
            XMMATRIX proj = XMMatrixPerspectiveFovLH(XM_PIDIV4, (float)rc.right / (float)rc.bottom, 0.1f, 100.0f);
            
            ShaderData cb;
            XMStoreFloat4x4(&cb.viewProj, XMMatrixTranspose(XMMatrixMultiply(view, proj)));
            cb.u_time = t;

            float clearCol[4] = {0.0f, 0.0f, 0.0f, 1.0f};
            g_context->ClearRenderTargetView(g_renderTargetView, clearCol);
            g_context->ClearDepthStencilView(g_depthView, D3D11_CLEAR_DEPTH, 1.0f, 0);

            g_context->UpdateSubresource(g_constantBuffer, 0, NULL, &cb, 0, 0);
            g_context->VSSetConstantBuffers(0, 1, &g_constantBuffer);
            g_context->HSSetConstantBuffers(0, 1, &g_constantBuffer);
            g_context->DSSetConstantBuffers(0, 1, &g_constantBuffer);
            g_context->PSSetConstantBuffers(0, 1, &g_constantBuffer);
            g_context->OMSetRenderTargets(1, &g_renderTargetView, g_depthView);
            
            D3D11_VIEWPORT vp = { 0, 0, (float)rc.right, (float)rc.bottom, 0, 1 };
            g_context->RSSetViewports(1, &vp);

            // =====================================================================
            // 1. DRAW SURFACE PATCH
            // =====================================================================
            // Unbind layout explicitly so the patch procedural SV_VertexID works
            g_context->IASetInputLayout(NULL); 

            for (auto& unit : g_units) {
                g_context->VSSetShader(unit.vs, NULL, 0);
                g_context->HSSetShader(unit.hs, NULL, 0);
                g_context->DSSetShader(unit.ds, NULL, 0);
                g_context->PSSetShader(unit.ps, NULL, 0);
                
                // Enforce patch-list layout
                g_context->IASetPrimitiveTopology(unit.topology);
                g_context->Draw(unit.vertexCount, 0);
                
                // Clear structural stages
                g_context->HSSetShader(NULL, NULL, 0);
                g_context->DSSetShader(NULL, NULL, 0);
            }

            // =====================================================================
            // 2. DRAW LATTICE SEGMENT RAILS
            // =====================================================================
            UINT stride = sizeof(Vertex3D); UINT offset = 0;
            g_context->IASetVertexBuffers(0, 1, &g_lineVertexBuffer, &stride, &offset);
            g_context->IASetIndexBuffer(g_lineIndexBuffer, DXGI_FORMAT_R32_UINT, 0);
            g_context->IASetInputLayout(g_lineInputLayout);
            g_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            g_context->VSSetShader(g_lineVS, NULL, 0);
            g_context->PSSetShader(g_linePS, NULL, 0);
            g_context->DrawIndexedInstanced(g_lineIndexCount, 24, 0, 0, 0); 

            // =====================================================================
            // 3. DRAW CONTROL NODES (SPHERES)
            // =====================================================================
            g_context->IASetVertexBuffers(0, 1, &g_sphereVertexBuffer, &stride, &offset);
            g_context->IASetIndexBuffer(g_sphereIndexBuffer, DXGI_FORMAT_R32_UINT, 0);
            g_context->IASetInputLayout(g_cpInputLayout);
            g_context->VSSetShader(g_cpVS, NULL, 0);
            g_context->PSSetShader(g_cpPS, NULL, 0);
            g_context->DrawIndexedInstanced(g_sphereIndexCount, 16, 0, 0, 0);

            g_swapChain->Present(1, 0);
        }
    }
    return 0;
}