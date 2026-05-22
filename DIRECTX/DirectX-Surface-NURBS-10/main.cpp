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

// Simple vertex structure for the control point sphere mesh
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

// Control Point Visualization Resources
ID3D11VertexShader* g_cpVS = nullptr;
ID3D11PixelShader* g_cpPS = nullptr;
ID3D11InputLayout* g_cpInputLayout = nullptr;
ID3D11Buffer* g_sphereVertexBuffer = nullptr;
ID3D11Buffer* g_sphereIndexBuffer = nullptr;
UINT g_sphereIndexCount = 0;

// Camera State
XMFLOAT3 g_camPos = { 4.0f, 3.0f, -6.0f }; // Adjusted to focus directly on patch 3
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

// Procedural generator to create a tiny sphere mesh used for each control point
void CreateSphereMesh(float radius, UINT slices, UINT stacks) {
    std::vector<Vertex3D> vertices;
    std::vector<UINT> indices;

    for (UINT i = 0; i <= stacks; ++i) {
        float phi = XM_PI * (float)i / stacks;
        float sinPhi = sinf(phi);
        float cosPhi = cosf(phi);

        for (UINT j = 0; j <= slices; ++j) {
            float theta = XM_2PI * (float)j / slices;
            float sinTheta = sinf(theta);
            float cosTheta = cosf(theta);

            Vertex3D v;
            v.pos.x = radius * sinPhi * cosTheta;
            v.pos.y = radius * cosPhi;
            v.pos.z = radius * sinPhi * sinTheta;
            vertices.push_back(v);
        }
    }

    for (UINT i = 0; i < stacks; ++i) {
        for (UINT j = 0; j < slices; ++j) {
            UINT row1 = i * (slices + 1);
            UINT row2 = (i + 1) * (slices + 1);

            indices.push_back(row1 + j);
            indices.push_back(row2 + j);
            indices.push_back(row1 + j + 1);

            indices.push_back(row1 + j + 1);
            indices.push_back(row2 + j);
            indices.push_back(row2 + j + 1);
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

void CreateUnit(const wchar_t* vsPath, const wchar_t* hsPath, const wchar_t* dsPath, const wchar_t* psPath, UINT vCount, D3D11_PRIMITIVE_TOPOLOGY topo) {
    ShaderUnit unit;
    unit.vertexCount = vCount;
    unit.topology = topo;
    ID3DBlob *vsBlob = nullptr, *hsBlob = nullptr, *dsBlob = nullptr, *psBlob = nullptr, *err = nullptr;
    char* data = nullptr; size_t size = 0;

    if (SUCCEEDED(LoadShaderFile(vsPath, &data, &size))) {
        HRESULT hr = D3DCompile(data, size, NULL, NULL, NULL, "main", "vs_5_0", 0, 0, &vsBlob, &err);
        if (FAILED(hr)) HandleCompileError(err, vsPath);
        if (vsBlob) { g_device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), NULL, &unit.vs); vsBlob->Release(); }
        free(data);
    }

    if (SUCCEEDED(LoadShaderFile(hsPath, &data, &size))) {
        HRESULT hr = D3DCompile(data, size, NULL, NULL, NULL, "main", "hs_5_0", 0, 0, &hsBlob, &err);
        if (FAILED(hr)) HandleCompileError(err, hsPath);
        if (hsBlob) { g_device->CreateHullShader(hsBlob->GetBufferPointer(), hsBlob->GetBufferSize(), NULL, &unit.hs); hsBlob->Release(); }
        free(data);
    }

    if (SUCCEEDED(LoadShaderFile(dsPath, &data, &size))) {
        HRESULT hr = D3DCompile(data, size, NULL, NULL, NULL, "main", "ds_5_0", 0, 0, &dsBlob, &err);
        if (FAILED(hr)) HandleCompileError(err, dsPath);
        if (dsBlob) { g_device->CreateDomainShader(dsBlob->GetBufferPointer(), dsBlob->GetBufferSize(), NULL, &unit.ds); dsBlob->Release(); }
        free(data);
    }

    if (SUCCEEDED(LoadShaderFile(psPath, &data, &size))) {
        HRESULT hr = D3DCompile(data, size, NULL, NULL, NULL, "main", "ps_5_0", 0, 0, &psBlob, &err);
        if (FAILED(hr)) HandleCompileError(err, psPath);
        if (psBlob) { g_device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), NULL, &unit.ps); psBlob->Release(); }
        free(data);
    }

    g_units.push_back(unit);
}

void BuildControlPointVisualizer() {
    ID3DBlob *vsBlob = nullptr, *psBlob = nullptr, *err = nullptr;
    char* data = nullptr; size_t size = 0;

    if (SUCCEEDED(LoadShaderFile(L"controlPointVS.hlsl", &data, &size))) {
        HRESULT hr = D3DCompile(data, size, NULL, NULL, NULL, "main", "vs_5_0", 0, 0, &vsBlob, &err);
        if (FAILED(hr)) HandleCompileError(err, L"controlPointVS.hlsl");
        if (vsBlob) {
            g_device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), NULL, &g_cpVS);
            D3D11_INPUT_ELEMENT_DESC ied[] = { { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 } };
            g_device->CreateInputLayout(ied, 1, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &g_cpInputLayout);
            vsBlob->Release();
        }
        free(data);
    }

    if (SUCCEEDED(LoadShaderFile(L"controlPointPS.hlsl", &data, &size))) {
        HRESULT hr = D3DCompile(data, size, NULL, NULL, NULL, "main", "ps_5_0", 0, 0, &psBlob, &err);
        if (FAILED(hr)) HandleCompileError(err, L"controlPointPS.hlsl");
        if (psBlob) { g_device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), NULL, &g_cpPS); psBlob->Release(); }
        free(data);
    }

    // Generate a sphere mesh template with a 0.08 radius unit scale
    CreateSphereMesh(0.08f, 12, 12);
}

LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show) {
    WNDCLASSW wc = {0}; wc.lpfnWndProc = WndProc; wc.hInstance = inst; wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.lpszClassName = L"DX11_3D_FPS";
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowExW(0, L"DX11_3D_FPS", L"3D Patch Spline Control Point Visualizer", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 1280, 720, 0, 0, inst, 0);

    DXGI_SWAP_CHAIN_DESC sd = {0};
    sd.BufferCount = 1; 
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; 
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1; 
    sd.Windowed = TRUE;

    D3D11CreateDeviceAndSwapChain(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, NULL, 0, D3D11_SDK_VERSION, &sd, &g_swapChain, &g_device, NULL, &g_context);

    ID3D11Texture2D* bb;
    g_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb);
    g_device->CreateRenderTargetView(bb, NULL, &g_renderTargetView);
    bb->Release();

    D3D11_TEXTURE2D_DESC dbd = {1280, 720, 1, 1, DXGI_FORMAT_D24_UNORM_S8_UINT, {1,0}, D3D11_USAGE_DEFAULT, D3D11_BIND_DEPTH_STENCIL, 0, 0};
    g_device->CreateTexture2D(&dbd, NULL, &g_depthBuffer);
    g_device->CreateDepthStencilView(g_depthBuffer, NULL, &g_depthView);

    D3D11_RASTERIZER_DESC rd = {};  
    rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; 
    g_device->CreateRasterizerState(&rd, &g_rasterState);
    g_context->RSSetState(g_rasterState);

    D3D11_BUFFER_DESC bd = { sizeof(ShaderData), D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER, 0, 0, 0 };
    g_device->CreateBuffer(&bd, NULL, &g_constantBuffer);
    
    // Main Spline Surface Patch Setup
    CreateUnit(L"vs3.hlsl", L"hs3.hlsl", L"ds3.hlsl", L"pixel3.hlsl", 16, D3D11_PRIMITIVE_TOPOLOGY_16_CONTROL_POINT_PATCHLIST);

    // Build the sub-unit configuration for sphere visualization
    BuildControlPointVisualizer();

    ShowCursor(FALSE);
    POINT lastMouse;
    GetCursorPos(&lastMouse);

    MSG msg = {0};
    LARGE_INTEGER freq, start;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&start);

    while (msg.message != WM_QUIT) {
        if (PeekMessage(&msg, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessage(&msg); }
        else {
            LARGE_INTEGER now; QueryPerformanceCounter(&now);
            float t = (float)(now.QuadPart - start.QuadPart) / freq.QuadPart;
            float dt = 0.016f;

            POINT currentMouse;
            GetCursorPos(&currentMouse);
            int dx = currentMouse.x - lastMouse.x;
            int dy = currentMouse.y - lastMouse.y;
            
            g_yaw += dx * g_mouseSens;
            g_pitch += dy * g_mouseSens;
            if (g_pitch > 1.5f) g_pitch = 1.5f;
            if (g_pitch < -1.5f) g_pitch = -1.5f;

            RECT wr; GetWindowRect(hwnd, &wr);
            int centerX = wr.left + (wr.right - wr.left) / 2;
            int centerY = wr.top + (wr.bottom - wr.top) / 2;
            SetCursorPos(centerX, centerY);
            lastMouse = { centerX, centerY };

            XMMATRIX rotationMatrix = XMMatrixRotationRollPitchYaw(g_pitch, g_yaw, 0);
            XMVECTOR camForward = XMVector3TransformCoord(XMVectorSet(0, 0, 1, 0), rotationMatrix);
            XMVECTOR camRight = XMVector3TransformCoord(XMVectorSet(1, 0, 0, 0), rotationMatrix);
            XMVECTOR posVec = XMLoadFloat3(&g_camPos);

            if (GetAsyncKeyState('W') & 0x8000) posVec = XMVectorAdd(posVec, XMVectorScale(camForward, g_camSpeed * dt));
            if (GetAsyncKeyState('S') & 0x8000) posVec = XMVectorSubtract(posVec, XMVectorScale(camForward, g_camSpeed * dt));
            if (GetAsyncKeyState('A') & 0x8000) posVec = XMVectorSubtract(posVec, XMVectorScale(camRight, g_camSpeed * dt));
            if (GetAsyncKeyState('D') & 0x8000) posVec = XMVectorAdd(posVec, XMVectorScale(camRight, g_camSpeed * dt));
            
            XMStoreFloat3(&g_camPos, posVec);

            XMMATRIX view = XMMatrixLookAtLH(posVec, XMVectorAdd(posVec, camForward), XMVectorSet(0, 1, 0, 0));
            RECT rc; GetClientRect(hwnd, &rc);
            float aspect = (float)rc.right / (float)rc.bottom;
            XMMATRIX proj = XMMatrixPerspectiveFovLH(XM_PIDIV4, aspect, 0.1f, 100.0f);
            XMMATRIX viewProj = XMMatrixMultiply(view, proj);

            ShaderData cb;
            XMStoreFloat4x4(&cb.viewProj, XMMatrixTranspose(viewProj));
            cb.u_time = t;

            float clearCol[4] = {0.0f, 0.0f, 0.0f, 1.0f}; // Pure Black environment style preference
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

            // 1. DRAW TESS_SURFACE PATCH
            for (auto& unit : g_units) {
                g_context->VSSetShader(unit.vs, NULL, 0);
                g_context->HSSetShader(unit.hs, NULL, 0);
                g_context->DSSetShader(unit.ds, NULL, 0);
                g_context->PSSetShader(unit.ps, NULL, 0);
                g_context->IASetPrimitiveTopology(unit.topology);
                g_context->Draw(unit.vertexCount, 0);
                
                // Clear pipeline hooks to allow standard geometry processing next
                g_context->HSSetShader(NULL, NULL, 0);
                g_context->DSSetShader(NULL, NULL, 0);
            }

            // 2. DRAW CONTROL POINTS USING INSTANCED SPHERES
            UINT stride = sizeof(Vertex3D);
            UINT offset = 0;
            g_context->IASetVertexBuffers(0, 1, &g_sphereVertexBuffer, &stride, &offset);
            g_context->IASetIndexBuffer(g_sphereIndexBuffer, DXGI_FORMAT_R32_UINT, 0);
            g_context->IASetInputLayout(g_cpInputLayout);
            g_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

            g_context->VSSetShader(g_cpVS, NULL, 0);
            g_context->HSSetShader(NULL, NULL, 0);
            g_context->DSSetShader(NULL, NULL, 0);
            g_context->PSSetShader(g_cpPS, NULL, 0);

            // Draw 16 instances (one instance per vertex calculation mapping)
            g_context->DrawIndexedInstanced(g_sphereIndexCount, 16, 0, 0, 0);

            g_swapChain->Present(1, 0);
        }
    }
    return 0;
}