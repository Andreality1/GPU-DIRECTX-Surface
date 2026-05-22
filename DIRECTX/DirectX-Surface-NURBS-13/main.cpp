#define WIN32_LEAN_AND_MEAN
#define UNICODE
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <vector>
#include <cmath>

// Cleaned up the absolute path to look for the DirectXMath headers standardly
#include <DirectXMath.h> 

using namespace DirectX;

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")

// =================================================================================
// OPTIMIZATION: DEDICATED GPU FORCE EXPORTS (Isolated cleanly for MSVC Linker)
// =================================================================================
extern "C" {
    __declspec(dllexport) DWORD NvOptimusEnablement = 0x00000001;
    __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

// Struct definitions matching vertex layout expectations
struct Vertex3D {
    XMFLOAT3 pos;
};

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

struct InstanceData {
    XMFLOAT3 gridOffset;
    float padding;
};

// Globals - Core Pipeline
ID3D11Device* g_device = nullptr;
ID3D11DeviceContext* g_context = nullptr;
IDXGISwapChain* g_swapChain = nullptr;
ID3D11RenderTargetView* g_renderTargetView = nullptr;
ID3D11Buffer* g_constantBuffer = nullptr;
ID3D11Texture2D* g_depthBuffer = nullptr;
ID3D11DepthStencilView* g_depthView = nullptr;
ID3D11RasterizerState* g_rasterState = nullptr;
std::vector<ShaderUnit> g_units;

// Globals - Patches Instancing Data
ID3D11Buffer* g_instanceBuffer = nullptr;
ID3D11Buffer* g_dummyPatchBuffer = nullptr; // OPTIMIZATION: Keeps Slot 0 active
ID3D11InputLayout* g_patchInputLayout = nullptr;
const UINT g_instanceCount = 81; // 9 x 9 Grid

// Globals - Lines & Spheres Lattice Geometry
ID3D11Buffer* g_lineVertexBuffer = nullptr;
ID3D11Buffer* g_lineIndexBuffer = nullptr;
ID3D11InputLayout* g_lineInputLayout = nullptr;
ID3D11VertexShader* g_lineVS = nullptr;
ID3D11PixelShader* g_linePS = nullptr;
UINT g_lineIndexCount = 0;

ID3D11Buffer* g_sphereVertexBuffer = nullptr;
ID3D11Buffer* g_sphereIndexBuffer = nullptr;
ID3D11InputLayout* g_cpInputLayout = nullptr;
ID3D11VertexShader* g_cpVS = nullptr;
ID3D11PixelShader* g_cpPS = nullptr;
UINT g_sphereIndexCount = 0;

// Camera State variables
XMFLOAT3 g_camPos = { 4.0f, 6.0f, -15.0f };
float g_yaw = 0.0f;   
float g_pitch = 0.3f; 
float g_camSpeed = 8.0f;
float g_mouseSens = 0.002f;

// Helpers
HRESULT LoadShaderFile(const wchar_t* path, char** outData, size_t* outSize) {
    HANDLE hFile = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) return E_FAIL; 
    
    DWORD size = GetFileSize(hFile, NULL);
    *outData = (char*)malloc(size + 1);
    if (!*outData) { CloseHandle(hFile); return E_OUTOFMEMORY; }
    
    ReadFile(hFile, *outData, size, NULL, NULL);
    (*outData)[size] = '\0'; *outSize = (size_t)size;
    CloseHandle(hFile);
    return S_OK;
}

void HandleCompileError(ID3DBlob* errorBlob, const wchar_t* shaderPath) {
    if (errorBlob) {
        const char* compileErrors = (const char*)errorBlob->GetBufferPointer();
        OutputDebugStringA(compileErrors);
        MessageBoxA(NULL, compileErrors, "Shader Compile Error", MB_OK | MB_ICONERROR);
        errorBlob->Release();
    }
}

// Procedural Generation for Lattice Rails & Sphere Meshes
void GenerateCylinderGeometry(std::vector<Vertex3D>& vertices, std::vector<UINT>& indices) {
    const int radialSlices = 6;
    float radius = 0.04f;
    for (int i = 0; i <= radialSlices; ++i) {
        float theta = ((float)i / radialSlices) * 2.0f * 3.14159265f;
        float x = cosf(theta) * radius;
        float y = sinf(theta) * radius;
        vertices.push_back({ XMFLOAT3(x, y, 0.0f) });
        vertices.push_back({ XMFLOAT3(x, y, 1.0f) });
    }
    for (int i = 0; i < radialSlices; ++i) {
        UINT i0 = i * 2; UINT i1 = i0 + 1;
        UINT i2 = (i + 1) * 2; UINT i3 = i2 + 1;
        indices.push_back(i0); indices.push_back(i1); indices.push_back(i2);
        indices.push_back(i1); indices.push_back(i3); indices.push_back(i2);
    }
}

void GenerateSphereGeometry(std::vector<Vertex3D>& vertices, std::vector<UINT>& indices) {
    const int slices = 12; const int stacks = 12;
    float radius = 0.12f;
    for (int i = 0; i <= stacks; ++i) {
        float phi = 3.14159265f * (float)i / stacks;
        for (int j = 0; j <= slices; ++j) {
            float theta = 2.0f * 3.14159265f * (float)j / slices;
            float x = radius * sinf(phi) * cosf(theta);
            float y = radius * cosf(phi);
            float z = radius * sinf(phi) * sinf(theta);
            vertices.push_back({ XMFLOAT3(x, y, z) });
        }
    }
    for (int i = 0; i < stacks; ++i) {
        for (int j = 0; j < slices; ++j) {
            UINT row1 = i * (slices + 1); UINT row2 = (i + 1) * (slices + 1);
            indices.push_back(row1 + j); indices.push_back(row2 + j); indices.push_back(row1 + j + 1);
            indices.push_back(row1 + j + 1); indices.push_back(row2 + j); indices.push_back(row2 + j + 1);
        }
    }
}

void CreatePatchUnit(const wchar_t* vsPath, const wchar_t* hsPath, const wchar_t* dsPath, const wchar_t* psPath, UINT vCount, D3D11_PRIMITIVE_TOPOLOGY topo) {
    ShaderUnit unit;
    unit.vertexCount = vCount;
    unit.topology = topo;
    ID3DBlob *vsBlob = nullptr, *hsBlob = nullptr, *dsBlob = nullptr, *psBlob = nullptr, *err = nullptr;
    char* data = nullptr; size_t size = 0;

    if (SUCCEEDED(LoadShaderFile(vsPath, &data, &size))) {
        D3DCompile(data, size, NULL, NULL, NULL, "main", "vs_5_0", 0, 0, &vsBlob, &err);
        if (err) HandleCompileError(err, vsPath);
        if (vsBlob) { 
            g_device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), NULL, &unit.vs); 
            D3D11_INPUT_ELEMENT_DESC layoutDesc[] = {
                { "INSTANCE_OFFSET", 0, DXGI_FORMAT_R32G32B32_FLOAT, 1, 0, D3D11_INPUT_PER_INSTANCE_DATA, 1 }
            };
            g_device->CreateInputLayout(layoutDesc, 1, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &g_patchInputLayout);
            vsBlob->Release(); 
        }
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

LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(h, m, w, l);
}

// Fixed Entry point structure standard for MSVC compilation
int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmd, int show) {
    WNDCLASSW wc = {0}; wc.lpfnWndProc = WndProc; wc.hInstance = inst; wc.hCursor = LoadCursor(NULL, IDC_ARROW); wc.lpszClassName = L"DX11_3D_PATCH_GRID";
    RegisterClassW(&wc);
    HWND hwnd = CreateWindowExW(0, L"DX11_3D_PATCH_GRID", L"DirectX 11 - 9x9 Instanced Complex Bezier Patches & Lattice", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 1280, 720, 0, 0, inst, 0);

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
    
    // =====================================================================
    // 1. INITIALIZE PATCH GRID INSTANCE RESOURCE (VB SLOT 1)
    // =====================================================================
    std::vector<InstanceData> instances(g_instanceCount);
    float patchSpacing = 8.0f; int idx = 0;
    for (int x = -4; x <= 4; ++x) {
        for (int z = -4; z <= 4; ++z) {
            instances[idx].gridOffset = XMFLOAT3((float)x * patchSpacing, 0.0f, (float)z * patchSpacing);
            instances[idx].padding = 0.0f;
            idx++;
        }
    }
    D3D11_BUFFER_DESC instDesc = { sizeof(InstanceData) * g_instanceCount, D3D11_USAGE_DEFAULT, D3D11_BIND_VERTEX_BUFFER, 0, 0, 0 };
    D3D11_SUBRESOURCE_DATA instData = { instances.data() };
    g_device->CreateBuffer(&instDesc, &instData, &g_instanceBuffer);

    // OPTIMIZATION: Generate 16 control points worth of space to keep Slot 0 populated
    std::vector<Vertex3D> dummyVertices(16, Vertex3D{ XMFLOAT3(0,0,0) });
    D3D11_BUFFER_DESC dummyDesc = { sizeof(Vertex3D) * 16, D3D11_USAGE_DEFAULT, D3D11_BIND_VERTEX_BUFFER, 0, 0, 0 };
    D3D11_SUBRESOURCE_DATA dummyData = { dummyVertices.data() };
    g_device->CreateBuffer(&dummyDesc, &dummyData, &g_dummyPatchBuffer);

    CreatePatchUnit(L"vs3.hlsl", L"hs3.hlsl", L"ds3.hlsl", L"pixel3.hlsl", 16, D3D11_PRIMITIVE_TOPOLOGY_16_CONTROL_POINT_PATCHLIST);

    // =====================================================================
    // 2. COMPILE LATTICE WIRE RAILS AND GEOMETRY BUFFERS
    // =====================================================================
    char* sData = nullptr; size_t sSize = 0; ID3DBlob *vsBlob = nullptr, *psBlob = nullptr, *err = nullptr;
    D3D11_INPUT_ELEMENT_DESC inputDesc[] = { { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 } };

    if (SUCCEEDED(LoadShaderFile(L"controlPointLineVS.hlsl", &sData, &sSize))) {
        D3DCompile(sData, sSize, NULL, NULL, NULL, "main", "vs_5_0", 0, 0, &vsBlob, &err);
        if (vsBlob) {
            g_device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), NULL, &g_lineVS);
            g_device->CreateInputLayout(inputDesc, 1, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &g_lineInputLayout);
            vsBlob->Release();
        }
        free(sData);
    }
    if (SUCCEEDED(LoadShaderFile(L"controlPointLinePS.hlsl", &sData, &sSize))) {
        D3DCompile(sData, sSize, NULL, NULL, NULL, "main", "ps_5_0", 0, 0, &psBlob, NULL);
        if (psBlob) { g_device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), NULL, &g_linePS); psBlob->Release(); }
        free(sData);
    }
    std::vector<Vertex3D> lineVertices; std::vector<UINT> lineIndices;
    GenerateCylinderGeometry(lineVertices, lineIndices);
    g_lineIndexCount = (UINT)lineIndices.size();

    D3D11_BUFFER_DESC lvbDesc = { (UINT)(sizeof(Vertex3D) * lineVertices.size()), D3D11_USAGE_DEFAULT, D3D11_BIND_VERTEX_BUFFER, 0, 0, 0 };
    D3D11_SUBRESOURCE_DATA lvbData = { lineVertices.data() };
    g_device->CreateBuffer(&lvbDesc, &lvbData, &g_lineVertexBuffer);

    D3D11_BUFFER_DESC libDesc = { (UINT)(sizeof(UINT) * lineIndices.size()), D3D11_USAGE_DEFAULT, D3D11_BIND_INDEX_BUFFER, 0, 0, 0 };
    D3D11_SUBRESOURCE_DATA libData = { lineIndices.data() };
    g_device->CreateBuffer(&libDesc, &libData, &g_lineIndexBuffer);

    // =====================================================================
    // 3. COMPILE SPHERE NODES AND GEOMETRY BUFFERS
    // =====================================================================
    if (SUCCEEDED(LoadShaderFile(L"controlPointVS.hlsl", &sData, &sSize))) {
        D3DCompile(sData, sSize, NULL, NULL, NULL, "main", "vs_5_0", 0, 0, &vsBlob, NULL);
        if (vsBlob) {
            g_device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), NULL, &g_cpVS);
            g_device->CreateInputLayout(inputDesc, 1, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &g_cpInputLayout);
            vsBlob->Release();
        }
        free(sData);
    }
    if (SUCCEEDED(LoadShaderFile(L"controlPointPS.hlsl", &sData, &sSize))) {
        D3DCompile(sData, sSize, NULL, NULL, NULL, "main", "ps_5_0", 0, 0, &psBlob, NULL);
        if (psBlob) { g_device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), NULL, &g_cpPS); psBlob->Release(); }
        free(sData);
    }
    std::vector<Vertex3D> sphereVertices; std::vector<UINT> sphereIndices;
    GenerateSphereGeometry(sphereVertices, sphereIndices);
    g_sphereIndexCount = (UINT)sphereIndices.size();

    D3D11_BUFFER_DESC svbDesc = { (UINT)(sizeof(Vertex3D) * sphereVertices.size()), D3D11_USAGE_DEFAULT, D3D11_BIND_VERTEX_BUFFER, 0, 0, 0 };
    D3D11_SUBRESOURCE_DATA svbData = { sphereVertices.data() };
    g_device->CreateBuffer(&svbDesc, &svbData, &g_sphereVertexBuffer);

    D3D11_BUFFER_DESC sibDesc = { (UINT)(sizeof(UINT) * sphereIndices.size()), D3D11_USAGE_DEFAULT, D3D11_BIND_INDEX_BUFFER, 0, 0, 0 };
    D3D11_SUBRESOURCE_DATA sibData = { sphereIndices.data() };
    g_device->CreateBuffer(&sibDesc, &sibData, &g_sphereIndexBuffer);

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
            int dx = currentMouse.x - lastMouse.x; int dy = currentMouse.y - lastMouse.y;
            g_yaw += dx * g_mouseSens; g_pitch += dy * g_mouseSens;
            if (g_pitch > 1.5f) g_pitch = 1.5f; if (g_pitch < -1.5f) g_pitch = -1.5f;

            RECT wr; GetWindowRect(hwnd, &wr);
            int centerX = wr.left + (wr.right - wr.left) / 2; int centerY = wr.top + (wr.bottom - wr.top) / 2;
            SetCursorPos(centerX, centerY); lastMouse = { centerX, centerY };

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
            XMMATRIX proj = XMMatrixPerspectiveFovLH(XM_PIDIV4, (float)rc.right / (float)rc.bottom, 0.1f, 200.0f);
            XMMATRIX viewProj = XMMatrixMultiply(view, proj);

            ShaderData cb; XMStoreFloat4x4(&cb.viewProj, XMMatrixTranspose(viewProj)); cb.u_time = t;

            float clearCol[4] = {0.02f, 0.02f, 0.05f, 1.0f};
            g_context->ClearRenderTargetView(g_renderTargetView, clearCol);
            g_context->ClearDepthStencilView(g_depthView, D3D11_CLEAR_DEPTH, 1.0f, 0);

            g_context->UpdateSubresource(g_constantBuffer, 0, NULL, &cb, 0, 0);
            g_context->VSSetConstantBuffers(0, 1, &g_constantBuffer);
            g_context->HSSetConstantBuffers(0, 1, &g_constantBuffer);
            g_context->DSSetConstantBuffers(0, 1, &g_constantBuffer);
            g_context->PSSetConstantBuffers(0, 1, &g_constantBuffer);
            g_context->OMSetRenderTargets(1, &g_renderTargetView, g_depthView);

            D3D11_VIEWPORT vp = { 0, 0, (float)rc.right, (float)rc.bottom, 0, 1 }; g_context->RSSetViewports(1, &vp);

            // ----------------------------------------------------------------=
            // STAGE A: DRAW 9x9 GRID OF PATCHES
            // ----------------------------------------------------------------=
            g_context->IASetInputLayout(g_patchInputLayout);
            
            // Set Slot 0 to structural dummy and Slot 1 to our active instance offsets
            UINT strides[2] = { sizeof(Vertex3D), sizeof(InstanceData) }; 
            UINT offsets[2] = { 0, 0 };
            ID3D11Buffer* buffers[2] = { g_dummyPatchBuffer, g_instanceBuffer };
            g_context->IASetVertexBuffers(0, 2, buffers, strides, offsets);

            for (auto& unit : g_units) {
                g_context->VSSetShader(unit.vs, NULL, 0);
                g_context->HSSetShader(unit.hs, NULL, 0);
                g_context->DSSetShader(unit.ds, NULL, 0);
                g_context->PSSetShader(unit.ps, NULL, 0);
                g_context->IASetPrimitiveTopology(unit.topology);
                g_context->DrawInstanced(unit.vertexCount, g_instanceCount, 0, 0);
                
                g_context->HSSetShader(NULL, NULL, 0);
                g_context->DSSetShader(NULL, NULL, 0);
            }

            // Unbind Slot 1 Instance stream safely
            ID3D11Buffer* nullBuffers[2] = { nullptr, nullptr }; UINT zero[2] = { 0, 0 };
            g_context->IASetVertexBuffers(0, 2, nullBuffers, zero, zero);

            // ----------------------------------------------------------------=
            // STAGE B: DRAW 9x9 GRID * 24 SEGMENT RAILS
            // ----------------------------------------------------------------=
            UINT geomStride = sizeof(Vertex3D); UINT geomOffset = 0;
            g_context->IASetVertexBuffers(0, 1, &g_lineVertexBuffer, &geomStride, &geomOffset);
            g_context->IASetIndexBuffer(g_lineIndexBuffer, DXGI_FORMAT_R32_UINT, 0);
            g_context->IASetInputLayout(g_lineInputLayout);
            g_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            g_context->VSSetShader(g_lineVS, NULL, 0);
            g_context->PSSetShader(g_linePS, NULL, 0);
            g_context->DrawIndexedInstanced(g_lineIndexCount, g_instanceCount * 24, 0, 0, 0); 

            // ----------------------------------------------------------------=
            // STAGE C: DRAW 9x9 GRID * 16 NODES (SPHERES)
            // ----------------------------------------------------------------=
            g_context->IASetVertexBuffers(0, 1, &g_sphereVertexBuffer, &geomStride, &geomOffset);
            g_context->IASetIndexBuffer(g_sphereIndexBuffer, DXGI_FORMAT_R32_UINT, 0);
            g_context->IASetInputLayout(g_cpInputLayout);
            g_context->VSSetShader(g_cpVS, NULL, 0);
            g_context->PSSetShader(g_cpPS, NULL, 0);
            g_context->DrawIndexedInstanced(g_sphereIndexCount, g_instanceCount * 16, 0, 0, 0);

            g_swapChain->Present(1, 0);
        }
    }
    return 0;
}