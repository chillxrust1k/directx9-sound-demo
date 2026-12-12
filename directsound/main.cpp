#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <d3d9.h>
#include <dsound.h>
#include <cmath>

LPDIRECT3D9           g_pD3D       = nullptr;
LPDIRECT3DDEVICE9     g_pD3DDevice = nullptr;
LPDIRECTSOUND8        g_pDS        = nullptr;

LPDIRECTSOUNDBUFFER   g_pSoundBuffers[8] = { nullptr };

float g_posX = 0.0f, g_posY = 0.0f;
float g_rotationX = 0.0f, g_rotationY = 0.0f;
float g_scale = 1.0f;

struct CustomVertex {
    float x, y, z;
    DWORD color;
};
#define D3DFVF_CUSTOMVERTEX (D3DFVF_XYZ | D3DFVF_DIFFUSE)

LPDIRECT3DVERTEXBUFFER9 g_pVB = nullptr;
LPDIRECT3DINDEXBUFFER9  g_pIB = nullptr;

void PlayEffect(int index) {
    if (index >= 0 && index < 8 && g_pSoundBuffers[index]) {
        DWORD status = 0;
        g_pSoundBuffers[index]->GetStatus(&status);
        if (!(status & DSBSTATUS_PLAYING)) {
            g_pSoundBuffers[index]->SetCurrentPosition(0);
            g_pSoundBuffers[index]->Play(0, 0, 0);
        }
    }
}

LPDIRECTSOUNDBUFFER LoadWav(const char* filename) {
    if (!g_pDS) return nullptr;

    HANDLE hFile = CreateFileA(filename, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (hFile == INVALID_HANDLE_VALUE) return nullptr;

    DWORD bytesRead = 0;
    char chunkId[4] = { 0 };

    // 1. Проверка формата RIFF/WAVE
    ReadFile(hFile, chunkId, 4, &bytesRead, NULL);
    if (memcmp(chunkId, "RIFF", 4) != 0) { CloseHandle(hFile); return nullptr; }

    SetFilePointer(hFile, 8, NULL, FILE_BEGIN); // Пропуск размера RIFF
    ReadFile(hFile, chunkId, 4, &bytesRead, NULL);
    if (memcmp(chunkId, "WAVE", 4) != 0) { CloseHandle(hFile); return nullptr; }

    WAVEFORMATEX wfx = {};
    DWORD dataSize = 0;
    DWORD dataOffset = 0;

    // 2. Динамический поиск блоков 'fmt ' и 'data'
    while (ReadFile(hFile, chunkId, 4, &bytesRead, NULL) && bytesRead == 4) {
        DWORD chunkSize = 0;
        ReadFile(hFile, &chunkSize, 4, &bytesRead, NULL);

        if (memcmp(chunkId, "fmt ", 4) == 0) {
            ReadFile(hFile, &wfx, sizeof(PCMWAVEFORMAT), &bytesRead, NULL);
            wfx.cbSize = 0;
            if (chunkSize > sizeof(PCMWAVEFORMAT)) {
                SetFilePointer(hFile, chunkSize - sizeof(PCMWAVEFORMAT), NULL, FILE_CURRENT);
            }
        }
        else if (memcmp(chunkId, "data", 4) == 0) {
            dataSize = chunkSize;
            dataOffset = SetFilePointer(hFile, 0, NULL, FILE_CURRENT);
            break;
        }
        else {
            SetFilePointer(hFile, chunkSize, NULL, FILE_CURRENT);
        }
    }

    if (dataSize == 0 || wfx.wFormatTag != WAVE_FORMAT_PCM) {
        CloseHandle(hFile);
        return nullptr;
    }

    // 3. Создание буфера DirectSound
    DSBUFFERDESC dsbd = {};
    dsbd.dwSize = sizeof(DSBUFFERDESC);
    dsbd.dwFlags = DSBCAPS_CTRLVOLUME | DSBCAPS_GLOBALFOCUS;
    dsbd.dwBufferBytes = dataSize;
    dsbd.lpwfxFormat = &wfx;

    LPDIRECTSOUNDBUFFER pBuffer = nullptr;
    if (FAILED(g_pDS->CreateSoundBuffer(&dsbd, &pBuffer, NULL))) {
        CloseHandle(hFile);
        return nullptr;
    }

    // 4. Заполнение буфера данных
    void* pBufferData = nullptr;
    DWORD bufferSize = 0;
    SetFilePointer(hFile, dataOffset, NULL, FILE_BEGIN);

    if (SUCCEEDED(pBuffer->Lock(0, dataSize, &pBufferData, &bufferSize, NULL, NULL, 0))) {
        ReadFile(hFile, pBufferData, dataSize, &bytesRead, NULL);
        pBuffer->Unlock(pBufferData, bufferSize, NULL, 0);
    }

    // 5. Закрытие файла после завершения чтения
    CloseHandle(hFile);
    return pBuffer;
}

bool InitDSound(HWND hWnd) {
    if (FAILED(DirectSoundCreate8(NULL, &g_pDS, NULL))) return false;
    if (FAILED(g_pDS->SetCooperativeLevel(hWnd, DSSCL_NORMAL))) return false;

    g_pSoundBuffers[0] = LoadWav("sounds/move_forward.wav");
    g_pSoundBuffers[1] = LoadWav("sounds/move_backward.wav");
    g_pSoundBuffers[2] = LoadWav("sounds/move_left.wav");
    g_pSoundBuffers[3] = LoadWav("sounds/move_right.wav");
    g_pSoundBuffers[4] = LoadWav("sounds/rot_cw.wav");
    g_pSoundBuffers[5] = LoadWav("sounds/rot_ccw.wav");
    g_pSoundBuffers[6] = LoadWav("sounds/scale_up.wav");
    g_pSoundBuffers[7] = LoadWav("sounds/scale_down.wav");

    return true;
}

bool InitD3D(HWND hWnd) {
    g_pD3D = Direct3DCreate9(D3D_SDK_VERSION);
    if (!g_pD3D) return false;

    D3DPRESENT_PARAMETERS d3dpp = {};
    d3dpp.Windowed = TRUE;
    d3dpp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    d3dpp.BackBufferFormat = D3DFMT_UNKNOWN;
    d3dpp.EnableAutoDepthStencil = TRUE;
    d3dpp.AutoDepthStencilFormat = D3DFMT_D16;

    if (FAILED(g_pD3D->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hWnd,
                                     D3DCREATE_SOFTWARE_VERTEXPROCESSING,
                                     &d3dpp, &g_pD3DDevice))) {
        return false;
    }

    g_pD3DDevice->SetRenderState(D3DRS_LIGHTING, FALSE);
    g_pD3DDevice->SetRenderState(D3DRS_ZENABLE, TRUE);
    g_pD3DDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);

    CustomVertex vertices[] = {
        { -0.2f, -0.2f, -0.2f, 0xFFFF0000 },
        { -0.2f,  0.2f, -0.2f, 0xFF00FF00 },
        {  0.2f,  0.2f, -0.2f, 0xFF0000FF },
        {  0.2f, -0.2f, -0.2f, 0xFFFFFF00 },
        { -0.2f, -0.2f,  0.2f, 0xFFFF00FF },
        { -0.2f,  0.2f,  0.2f, 0xFF00FFFF },
        {  0.2f,  0.2f,  0.2f, 0xFFFFFFFF },
        {  0.2f, -0.2f,  0.2f, 0xFF888888 },
    };

    g_pD3DDevice->CreateVertexBuffer(sizeof(vertices), 0, D3DFVF_CUSTOMVERTEX, D3DPOOL_DEFAULT, &g_pVB, NULL);
    void* pVoid;
    g_pVB->Lock(0, sizeof(vertices), (void**)&pVoid, 0);
    memcpy(pVoid, vertices, sizeof(vertices));
    g_pVB->Unlock();

    short indices[] = {
        0, 1, 2,  0, 2, 3,
        4, 6, 5,  4, 7, 6,
        4, 5, 1,  4, 1, 0,
        3, 2, 6,  3, 6, 7,
        1, 5, 6,  1, 6, 2,
        4, 0, 3,  4, 3, 7 
    };

    g_pD3DDevice->CreateIndexBuffer(sizeof(indices), 0, D3DFMT_INDEX16, D3DPOOL_DEFAULT, &g_pIB, NULL);
    g_pIB->Lock(0, sizeof(indices), (void**)&pVoid, 0);
    memcpy(pVoid, indices, sizeof(indices));
    g_pIB->Unlock();

    return true;
}

void ProcessInput() {
    if (GetAsyncKeyState(VK_UP) & 0x8000)    { g_posY += 0.005f; PlayEffect(0); }
    if (GetAsyncKeyState(VK_DOWN) & 0x8000)  { g_posY -= 0.005f; PlayEffect(1); }
    if (GetAsyncKeyState(VK_LEFT) & 0x8000)  { g_posX -= 0.005f; PlayEffect(2); }
    if (GetAsyncKeyState(VK_RIGHT) & 0x8000) { g_posX += 0.005f; PlayEffect(3); }

    if (GetAsyncKeyState('E') & 0x8000) { g_rotationY += 0.02f; g_rotationX += 0.01f; PlayEffect(4); }
    if (GetAsyncKeyState('Q') & 0x8000) { g_rotationY -= 0.02f; g_rotationX -= 0.01f; PlayEffect(5); }

    if (GetAsyncKeyState('W') & 0x8000) { g_scale += 0.005f; PlayEffect(6); }
    if (GetAsyncKeyState('S') & 0x8000) { g_scale -= 0.005f; PlayEffect(7); }
}

void Render() {
    if (!g_pD3DDevice) return;

    g_pD3DDevice->Clear(0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, D3DCOLOR_XRGB(30, 30, 30), 1.0f, 0);
    g_pD3DDevice->BeginScene();

    D3DMATRIX matView = {
        1, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 1, 0,
        0, 0, 2.5f, 1
    };
    g_pD3DDevice->SetTransform(D3DTS_VIEW, &matView);

    float fov = 3.14159f / 4.0f;
    float aspect = 1280.0f / 720.0f;
    float zn = 0.1f, zf = 100.0f;
    float h = 1.0f / tanf(fov / 2.0f);
    float w = h / aspect;

    D3DMATRIX matProj = {
        w,    0,    0,                     0,
        0,    h,    0,                     0,
        0,    0,    zf / (zf - zn),        1,
        0,    0,   -zn * zf / (zf - zn),   0
    };
    g_pD3DDevice->SetTransform(D3DTS_PROJECTION, &matProj);

    g_pD3DDevice->SetStreamSource(0, g_pVB, 0, sizeof(CustomVertex));
    g_pD3DDevice->SetIndices(g_pIB);
    g_pD3DDevice->SetFVF(D3DFVF_CUSTOMVERTEX);

    float offsetsX[3] = { -0.6f,  0.0f,  0.6f };
    float offsetsY[3] = { -0.2f,  0.3f, -0.2f };

    for (int i = 0; i < 3; i++) {
        float cx = cosf(g_rotationX), sx = sinf(g_rotationX);
        float cy = cosf(g_rotationY), sy = sinf(g_rotationY);

        D3DMATRIX matWorld = {
            g_scale * cy,        g_scale * (sx * sy), g_scale * (cx * sy), 0,
            0,                   g_scale * cx,        g_scale * (-sx),     0,
            g_scale * (-sy),     g_scale * (sx * cy), g_scale * (cx * cy), 0,
            g_posX + offsetsX[i], g_posY + offsetsY[i], 0,                 1
        };

        g_pD3DDevice->SetTransform(D3DTS_WORLD, &matWorld);
        g_pD3DDevice->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 0, 8, 0, 12);
    }

    g_pD3DDevice->EndScene();
    g_pD3DDevice->Present(NULL, NULL, NULL, NULL);
}

LRESULT CALLBACK WindowProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProc(hWnd, message, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int nCmdShow) {
    WNDCLASSEX wc = { sizeof(WNDCLASSEX), CS_CLASSDC, WindowProc, 0L, 0L, hInstance, NULL, NULL, NULL, NULL, "DX_Class", NULL };
    RegisterClassEx(&wc);

    HWND hWnd = CreateWindow("DX_Class", "PGiZ1",
                             WS_OVERLAPPEDWINDOW, 100, 100, 1280, 720,
                             NULL, NULL, hInstance, NULL);

    ShowWindow(hWnd, nCmdShow);

    if (InitD3D(hWnd) && InitDSound(hWnd)) {
        MSG msg = {};
        while (msg.message != WM_QUIT) {
            if (PeekMessage(&msg, NULL, 0U, 0U, PM_REMOVE)) {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            } else {
                ProcessInput();
                Render();
            }
        }
    }

    for (int i = 0; i < 8; i++) {
        if (g_pSoundBuffers[i]) g_pSoundBuffers[i]->Release();
    }
    if (g_pIB) g_pIB->Release();
    if (g_pVB) g_pVB->Release();
    if (g_pD3DDevice) g_pD3DDevice->Release();
    if (g_pD3D) g_pD3D->Release();
    if (g_pDS) g_pDS->Release();

    return 0;
}