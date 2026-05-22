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

// =================================================================================
// GPU OPTIMIZATION FORCES EXPORTS
// =================================================================================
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

struct VertexPosition {
    XMFLOAT3 pos;
};

struct ShaderData { 
    XMFLOAT4X4 viewProj; 
    float u_time; 
    float padding[3]; 
};

// --- Core Pipeline Globals ---
ID3D11Device* g_device = nullptr;
ID3D11DeviceContext* g_context = nullptr;
IDXGISwapChain* g_swapChain = nullptr;
ID3D11RenderTargetView* g_renderTargetView = nullptr;
ID3D11Buffer* g_constantBuffer = nullptr;
ID3D11Texture2D* g_depthBuffer = nullptr;
ID3D11DepthStencilView* g_depthView = nullptr;
ID3D11RasterizerState* g_rasterState = nullptr;
std::vector<ShaderUnit> g_units;

// --- Debug Sphere Globals (Control Nodes) ---
ID3D11Buffer* g_sphereVertexBuffer = nullptr;
ID3D11Buffer* g_sphereIndexBuffer = nullptr;
UINT g_sphereIndexCount = 0;
ID3D11VertexShader* g_controlPointVS = nullptr;
ID3D11PixelShader* g_controlPointPS = nullptr;
ID3D11InputLayout* g_controlPointInputLayout = nullptr;

// --- Debug Line Globals (Connecting Mesh Lattice) ---
ID3D11Buffer* g_lineVertexBuffer = nullptr;
ID3D11Buffer* g_lineIndexBuffer = nullptr;
UINT g_lineIndexCount = 0;
ID3D11VertexShader* g_controlPointLineVS = nullptr;
ID3D11PixelShader* g_controlPointLinePS = nullptr;

// --- Camera View State ---
XMFLOAT3 g_camPos = { 0.0f, 2.5f, -6.0f }; 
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

void CreateUnit(const wchar_t* vsPath, const wchar_t* hsPath, const wchar_t* dsPath, const wchar_t* psPath, UINT vCount, D3D11_PRIMITIVE_TOPOLOGY topo) {
    ShaderUnit unit;
    unit.vertexCount = vCount;
    unit.topology = topo;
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

void GenerateSphereMesh(float radius, UINT slices, UINT stacks) {
    std::vector<VertexPosition> vertices;
    std::vector<UINT> indices;

    for (UINT i = 0; i <= stacks; ++i) {
        float phi = XM_PI * (float)i / stacks;
        float sinPhi = sinf(phi);
        float cosPhi = cosf(phi);

        for (UINT j = 0; j <= slices; ++j) {
            float theta = XM_2PI * (float)j / slices;
            float sinTheta = sinf(theta);
            float cosTheta = cosf(theta);

            VertexPosition v;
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

    UINT vertexBufferSize = (UINT)(sizeof(VertexPosition) * vertices.size());
    D3D11_BUFFER_DESC vbd = { vertexBufferSize, D3D11_USAGE_IMMUTABLE, D3D11_BIND_VERTEX_BUFFER, 0, 0, 0 };
    D3D11_SUBRESOURCE_DATA vsd = { vertices.data(), 0, 0 };
    g_device->CreateBuffer(&vbd, &vsd, &g_sphereVertexBuffer);

    UINT indexBufferSize = (UINT)(sizeof(UINT) * g_sphereIndexCount);
    D3D11_BUFFER_DESC ibd = { indexBufferSize, D3D11_USAGE_IMMUTABLE, D3D11_BIND_INDEX_BUFFER, 0, 0, 0 };
    D3D11_SUBRESOURCE_DATA isd = { indices.data(), 0, 0 };
    g_device->CreateBuffer(&ibd, &isd, &g_sphereIndexBuffer);
}

void GenerateLineMesh() {
    float r = 0.015f; // Structural thickness profile for 3D layout line
    
    VertexPosition vertices[] = {
        { XMFLOAT3(-r, -r, 0.0f) }, { XMFLOAT3(-r,  r, 0.0f) },
        { XMFLOAT3( r,  r, 0.0f) }, { XMFLOAT3( r, -r, 0.0f) },
        { XMFLOAT3(-r, -r, 1.0f) }, { XMFLOAT3(-r,  r, 1.0f) },
        { XMFLOAT3( r,  r, 1.0f) }, { XMFLOAT3( r, -r, 1.0f) }
    };

    UINT indices[] = {
        0,1,2, 0,2,3, // Back
        4,6,5, 4,7,6, // Front
        4,5,1, 4,1,0, // Left
        3,2,6, 3,6,7, // Right
        1,5,6, 1,6,2, // Top
        4,0,3, 4,3,7  // Bottom
    };

    g_lineIndexCount = 36;

    D3D11_BUFFER_DESC vbd = { sizeof(vertices), D3D11_USAGE_IMMUTABLE, D3D11_BIND_VERTEX_BUFFER, 0, 0, 0 };
    D3D11_SUBRESOURCE_DATA vsd = { vertices, 0, 0 };
    g_device->CreateBuffer(&vbd, &vsd, &g_lineVertexBuffer);

    D3D11_BUFFER_DESC ibd = { sizeof(indices), D3D11_USAGE_IMMUTABLE, D3D11_BIND_INDEX_BUFFER, 0, 0, 0 };
    D3D11_SUBRESOURCE_DATA isd = { indices, 0, 0 };
    g_device->CreateBuffer(&ibd, &isd, &g_lineIndexBuffer);
}

LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show) {
    WNDCLASSW wc = {0}; wc.lpfnWndProc = WndProc; wc.hInstance = inst; wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.lpszClassName = L"DX11_3D_FPS";
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowExW(0, L"DX11_3D_FPS", L"3D FPS Look - Interactive Grid Framework", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 1280, 720, 0, 0, inst, 0);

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

    CreateUnit(L"vs1.hlsl", L"hs1.hlsl", L"ds1.hlsl", L"pixel1.hlsl", 16, D3D11_PRIMITIVE_TOPOLOGY_16_CONTROL_POINT_PATCHLIST);
    CreateUnit(L"vs2.hlsl", L"hs2.hlsl", L"ds2.hlsl", L"pixel2.hlsl", 16, D3D11_PRIMITIVE_TOPOLOGY_16_CONTROL_POINT_PATCHLIST);

    // Generate Procedural Diagnostic Geometries
    GenerateSphereMesh(0.06f, 12, 12);
    GenerateLineMesh();

    ID3DBlob *cpVSBlob = nullptr, *cpPSBlob = nullptr, *err = nullptr;
    char* shaderData = nullptr; size_t shaderSize = 0;

    // Compile & Bind Sphere Modules
    if (SUCCEEDED(LoadShaderFile(L"controlPointVS.hlsl", &shaderData, &shaderSize))) {
        D3DCompile(shaderData, shaderSize, NULL, NULL, NULL, "main", "vs_5_0", 0, 0, &cpVSBlob, &err);
        if (cpVSBlob) { 
            g_device->CreateVertexShader(cpVSBlob->GetBufferPointer(), cpVSBlob->GetBufferSize(), NULL, &g_controlPointVS); 
            D3D11_INPUT_ELEMENT_DESC layoutDesc[] = {
                { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 }
            };
            g_device->CreateInputLayout(layoutDesc, 1, cpVSBlob->GetBufferPointer(), cpVSBlob->GetBufferSize(), &g_controlPointInputLayout);
            cpVSBlob->Release(); 
        }
        free(shaderData);
    }
    if (SUCCEEDED(LoadShaderFile(L"controlPointPS.hlsl", &shaderData, &shaderSize))) {
        D3DCompile(shaderData, shaderSize, NULL, NULL, NULL, "main", "ps_5_0", 0, 0, &cpPSBlob, &err);
        if (cpPSBlob) { g_device->CreatePixelShader(cpPSBlob->GetBufferPointer(), cpPSBlob->GetBufferSize(), NULL, &g_controlPointPS); cpPSBlob->Release(); }
        free(shaderData);
    }

    // Compile & Bind Wireframe Link Modules
    if (SUCCEEDED(LoadShaderFile(L"controlPointLineVS.hlsl", &shaderData, &shaderSize))) {
        D3DCompile(shaderData, shaderSize, NULL, NULL, NULL, "main", "vs_5_0", 0, 0, &cpVSBlob, &err);
        if (cpVSBlob) { 
            g_device->CreateVertexShader(cpVSBlob->GetBufferPointer(), cpVSBlob->GetBufferSize(), NULL, &g_controlPointLineVS); 
            cpVSBlob->Release();
        }
        free(shaderData);
    }
    if (SUCCEEDED(LoadShaderFile(L"controlPointLinePS.hlsl", &shaderData, &shaderSize))) {
        D3DCompile(shaderData, shaderSize, NULL, NULL, NULL, "main", "ps_5_0", 0, 0, &cpPSBlob, &err);
        if (cpPSBlob) { g_device->CreatePixelShader(cpPSBlob->GetBufferPointer(), cpPSBlob->GetBufferSize(), NULL, &g_controlPointLinePS); cpPSBlob->Release(); }
        free(shaderData);
    }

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
            if (GetAsyncKeyState(VK_SPACE) & 0x8000) g_camPos.y += g_camSpeed * dt;
            if (GetAsyncKeyState(VK_LCONTROL) & 0x8000) g_camPos.y -= g_camSpeed * dt;
            
            XMStoreFloat3(&g_camPos, posVec);

            XMMATRIX view = XMMatrixLookAtLH(posVec, XMVectorAdd(posVec, camForward), XMVectorSet(0, 1, 0, 0));
            RECT rc; GetClientRect(hwnd, &rc);
            float aspect = (float)rc.right / (float)rc.bottom;
            XMMATRIX proj = XMMatrixPerspectiveFovLH(XM_PIDIV4, aspect, 0.1f, 100.0f);
            XMMATRIX viewProj = XMMatrixMultiply(view, proj);

            ShaderData cb;
            XMStoreFloat4x4(&cb.viewProj, XMMatrixTranspose(viewProj));
            cb.u_time = t;

            float clearCol[4] = {0.02f, 0.02f, 0.05f, 1.0f};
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

            // -------------------------------------------------------------
            // Pass 1: Render regular patches (Tessellation pipeline)
            // -------------------------------------------------------------
            g_context->IASetInputLayout(nullptr); 

            for (auto& unit : g_units) {
                g_context->VSSetShader(unit.vs, NULL, 0);
                g_context->HSSetShader(unit.hs, NULL, 0);
                g_context->DSSetShader(unit.ds, NULL, 0);
                g_context->PSSetShader(unit.ps, NULL, 0);
                g_context->IASetPrimitiveTopology(unit.topology);
                g_context->Draw(unit.vertexCount, 0);
            }

            // Unbind Hull/Domain pipeline elements before invoking raw layouts
            g_context->HSSetShader(nullptr, nullptr, 0);
            g_context->DSSetShader(nullptr, nullptr, 0);

            // -------------------------------------------------------------
            // Pass 2: Render Control Nodes (Hardware Instanced Spheres)
            // -------------------------------------------------------------
            if (g_controlPointVS && g_controlPointPS && g_sphereVertexBuffer) {
                g_context->IASetInputLayout(g_controlPointInputLayout);

                UINT stride = sizeof(VertexPosition);
                UINT offset = 0;
                g_context->IASetVertexBuffers(0, 1, &g_sphereVertexBuffer, &stride, &offset);
                g_context->IASetIndexBuffer(g_sphereIndexBuffer, DXGI_FORMAT_R32_UINT, 0);
                g_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

                g_context->VSSetShader(g_controlPointVS, nullptr, 0);
                g_context->PSSetShader(g_controlPointPS, nullptr, 0);

                g_context->DrawIndexedInstanced(g_sphereIndexCount, 32, 0, 0, 0);
            }

            // -------------------------------------------------------------
            // Pass 3: Render Inter-connecting Wires (Instanced Box Rails)
            // -------------------------------------------------------------
            if (g_controlPointLineVS && g_controlPointLinePS && g_lineVertexBuffer) {
                // Lines use the exact same input layout semantic ("POSITION") as spheres
                g_context->IASetInputLayout(g_controlPointInputLayout);

                UINT stride = sizeof(VertexPosition);
                UINT offset = 0;
                g_context->IASetVertexBuffers(0, 1, &g_lineVertexBuffer, &stride, &offset);
                g_context->IASetIndexBuffer(g_lineIndexBuffer, DXGI_FORMAT_R32_UINT, 0);
                g_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

                g_context->VSSetShader(g_controlPointLineVS, nullptr, 0);
                g_context->PSSetShader(g_controlPointLinePS, nullptr, 0);

                g_context->DrawIndexedInstanced(g_lineIndexCount, 48, 0, 0, 0);
            }

            g_swapChain->Present(1, 0);
        }
    }

    // Clean structural resources securely
    if (g_lineVertexBuffer) g_lineVertexBuffer->Release();
    if (g_lineIndexBuffer) g_lineIndexBuffer->Release();
    if (g_controlPointLineVS) g_controlPointLineVS->Release();
    if (g_controlPointLinePS) g_controlPointLinePS->Release();
    if (g_controlPointInputLayout) g_controlPointInputLayout->Release();
    if (g_sphereVertexBuffer) g_sphereVertexBuffer->Release();
    if (g_sphereIndexBuffer) g_sphereIndexBuffer->Release();
    if (g_controlPointVS) g_controlPointVS->Release();
    if (g_controlPointPS) g_controlPointPS->Release();
    for (auto& unit : g_units) unit.Release();
    if (g_constantBuffer) g_constantBuffer->Release();
    if (g_rasterState) g_rasterState->Release();
    if (g_depthView) g_depthView->Release();
    if (g_depthBuffer) g_depthBuffer->Release();
    if (g_renderTargetView) g_renderTargetView->Release();
    if (g_swapChain) g_swapChain->Release();
    if (g_context) g_context->Release();
    if (g_device) g_device->Release();

    return 0;
}