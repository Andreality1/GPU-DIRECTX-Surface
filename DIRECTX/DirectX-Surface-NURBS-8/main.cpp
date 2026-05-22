#define WIN32_LEAN_AND_MEAN
#define UNICODE
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <vector>
#include "C:\Users\Elity\Downloads\ShaderEntity\DIRECTX\ShaderShaderUnit-2\DirectXMath\DirectXMath.h"

using namespace DirectX;

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")

// =================================================================================
// OPTIMIZATION: DEDICATED GPU FORCE EXPORTS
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

// OPTIMIZATION: 16-byte alignment for constant buffers to match GPU architecture
struct ShaderData { 
    XMFLOAT4X4 viewProj; 
    float u_time; 
    float padding[3]; // Essential padding for GPU memory alignment
};

// INSTANCING DATA: Holds unique translation offsets for the grid
struct InstanceData {
    XMFLOAT3 gridOffset;
    float padding; // Alignment safety padding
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

// Instancing Globals
ID3D11Buffer* g_instanceBuffer = nullptr;
ID3D11InputLayout* g_inputLayout = nullptr;
const UINT g_instanceCount = 81; // 9 x 9 Grid

// Camera State
XMFLOAT3 g_camPos = { 0.0f, 5.0f, -15.0f }; // Pulled back slightly to visually capture the whole grid
float g_yaw = 0.0f;   
float g_pitch = 0.2f; 
float g_camSpeed = 5.0f;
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

void CreateUnit(const wchar_t* vsPath, const wchar_t* hsPath, const wchar_t* dsPath, const wchar_t* psPath, UINT vCount, D3D11_PRIMITIVE_TOPOLOGY topo) {
    ShaderUnit unit;
    unit.vertexCount = vCount;
    unit.topology = topo;
    ID3DBlob *vsBlob = nullptr, *hsBlob = nullptr, *dsBlob = nullptr, *psBlob = nullptr, *err = nullptr;
    char* data = nullptr; size_t size = 0;

    // VERTEX SHADER
    if (SUCCEEDED(LoadShaderFile(vsPath, &data, &size))) {
        HRESULT hr = D3DCompile(data, size, NULL, NULL, NULL, "main", "vs_5_0", 0, 0, &vsBlob, &err);
        if (FAILED(hr)) { HandleCompileError(err, vsPath); }
        if (vsBlob) { 
            g_device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), NULL, &unit.vs); 
            
            // Create Input Layout linking the Instance Buffer stream to the Vertex Shader
            D3D11_INPUT_ELEMENT_DESC layoutDesc[] = {
                { "INSTANCE_OFFSET", 0, DXGI_FORMAT_R32G32B32_FLOAT, 1, 0, D3D11_INPUT_PER_INSTANCE_DATA, 1 }
            };
            g_device->CreateInputLayout(layoutDesc, 1, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &g_inputLayout);
            
            vsBlob->Release(); 
        }
        free(data);
    } else {
        MessageBoxW(NULL, L"Could not find or open Vertex Shader file.", vsPath, MB_OK | MB_ICONERROR);
    }

    // HULL SHADER
    if (SUCCEEDED(LoadShaderFile(hsPath, &data, &size))) {
        HRESULT hr = D3DCompile(data, size, NULL, NULL, NULL, "main", "hs_5_0", 0, 0, &hsBlob, &err);
        if (FAILED(hr)) { HandleCompileError(err, hsPath); }
        if (hsBlob) { g_device->CreateHullShader(hsBlob->GetBufferPointer(), hsBlob->GetBufferSize(), NULL, &unit.hs); hsBlob->Release(); }
        free(data);
    } else {
        MessageBoxW(NULL, L"Could not find or open Hull Shader file.", hsPath, MB_OK | MB_ICONERROR);
    }

    // DOMAIN SHADER
    if (SUCCEEDED(LoadShaderFile(dsPath, &data, &size))) {
        HRESULT hr = D3DCompile(data, size, NULL, NULL, NULL, "main", "ds_5_0", 0, 0, &dsBlob, &err);
        if (FAILED(hr)) { HandleCompileError(err, dsPath); }
        if (dsBlob) { g_device->CreateDomainShader(dsBlob->GetBufferPointer(), dsBlob->GetBufferSize(), NULL, &unit.ds); dsBlob->Release(); }
        free(data);
    } else {
        MessageBoxW(NULL, L"Could not find or open Domain Shader file.", dsPath, MB_OK | MB_ICONERROR);
    }

    // PIXEL SHADER
    if (SUCCEEDED(LoadShaderFile(psPath, &data, &size))) {
        HRESULT hr = D3DCompile(data, size, NULL, NULL, NULL, "main", "ps_5_0", 0, 0, &psBlob, &err);
        if (FAILED(hr)) { HandleCompileError(err, psPath); }
        if (psBlob) { g_device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), NULL, &unit.ps); psBlob->Release(); }
        free(data);
    } else {
        MessageBoxW(NULL, L"Could not find or open Pixel Shader file.", psPath, MB_OK | MB_ICONERROR);
    }

    g_units.push_back(unit);
}

LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show) {
    WNDCLASSW wc = {0}; wc.lpfnWndProc = WndProc; wc.hInstance = inst; wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.lpszClassName = L"DX11_3D_FPS";
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowExW(0, L"DX11_3D_FPS", L"3D FPS Look - Hardware Instanced Grid", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 1280, 720, 0, 0, inst, 0);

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
    
    // ---------------------------------------------------------------------------
    // INITIALIZE INSTANCE BUFFER DATA FOR A 9x9 GRID
    // ---------------------------------------------------------------------------
    InstanceData instances[g_instanceCount];
    float patchSpacing = 8.0f; 
    int idx = 0;

    for (int x = -4; x <= 4; ++x) {
        for (int z = -4; z <= 4; ++z) {
            instances[idx].gridOffset = XMFLOAT3((float)x * patchSpacing, 0.0f, (float)z * patchSpacing);
            instances[idx].padding = 0.0f;
            idx++;
        }
    }

    D3D11_BUFFER_DESC instDesc = {};
    instDesc.Usage = D3D11_USAGE_DEFAULT;
    instDesc.ByteWidth = sizeof(InstanceData) * g_instanceCount;
    instDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    instDesc.CPUAccessFlags = 0;

    D3D11_SUBRESOURCE_DATA instData = {};
    instData.pSysMem = instances;
    g_device->CreateBuffer(&instDesc, &instData, &g_instanceBuffer);
    // ---------------------------------------------------------------------------

    // UNIT 3 (Third Bezier Surface) - Only unit active
    CreateUnit(L"vs3.hlsl", L"hs3.hlsl", L"ds3.hlsl", L"pixel3.hlsl", 16, D3D11_PRIMITIVE_TOPOLOGY_16_CONTROL_POINT_PATCHLIST);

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

            // Bind Input Layout and Instance Buffer to pipeline
            g_context->IASetInputLayout(g_inputLayout);
            UINT strides[1] = { sizeof(InstanceData) };
            UINT offsets[1] = { 0 };
            g_context->IASetVertexBuffers(1, 1, &g_instanceBuffer, strides, offsets);

            for (auto& unit : g_units) {
                g_context->VSSetShader(unit.vs, NULL, 0);
                g_context->HSSetShader(unit.hs, NULL, 0);
                g_context->DSSetShader(unit.ds, NULL, 0);
                g_context->PSSetShader(unit.ps, NULL, 0);
                g_context->IASetPrimitiveTopology(unit.topology);
                
                // RENDERING UPDATE: Changed from Draw() to DrawInstanced()
                g_context->DrawInstanced(unit.vertexCount, g_instanceCount, 0, 0);
                
                g_context->HSSetShader(NULL, NULL, 0);
                g_context->DSSetShader(NULL, NULL, 0);
            }
            g_swapChain->Present(1, 0);
        }
    }
    return 0;
}