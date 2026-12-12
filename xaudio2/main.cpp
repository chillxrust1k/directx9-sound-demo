#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <d3d9.h>
#include <xaudio2.h>
#include <cmath>

LPDIRECT3D9           g_pD3D       = nullptr;
LPDIRECT3DDEVICE9     g_pD3DDevice = nullptr;
LPDIRECT3DVERTEXBUFFER9 g_pVB      = nullptr;
LPDIRECT3DINDEXBUFFER9  g_pIB      = nullptr;

IXAudio2*               g_pXAudio2         = nullptr;
IXAudio2MasteringVoice* g_pMasteringVoice = nullptr;

struct SoundData {
    BYTE* pAudioData = nullptr;
    DWORD dataSize   = 0;
    WAVEFORMATEX wfx = {};
};

SoundData g_sounds[8];
IXAudio2SourceVoice* g_pSourceVoices[8] = { nullptr };

float g_posX = 0.0f, g_posY = 0.0f;
float g_rotationX = 0.0f, g_rotationY = 0.0f;
float g_scale = 1.0f;

struct CustomVertex {
    float x, y, z;
    DWORD color;
};
#define D3DFVF_CUSTOMVERTEX (D3DFVF_XYZ | D3DFVF_DIFFUSE)

void PlayEffect(int index) {
    if (index >= 0 && index < 8 && g_pSourceVoices[index]) {
        XAUDIO2_VOICE_STATE state;
        g_pSourceVoices[index]->GetState(&state);

        if (state.BuffersQueued == 0) {
            g_pSourceVoices[index]->Stop();
            g_pSourceVoices[index]->FlushSourceBuffers();

            XAUDIO2_BUFFER buffer = {};
            buffer.AudioBytes = g_sounds[index].dataSize;
            buffer.pAudioData = g_sounds[index].pAudioData;
            buffer.Flags = XAUDIO2_END_OF_STREAM;

            g_pSourceVoices[index]->SubmitSourceBuffer(&buffer);
            g_pSourceVoices[index]->Start(0);
        }
    }
}

bool LoadWav(const char* filename, SoundData& sound) {
    HANDLE hFile = CreateFileA(filename, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (hFile == INVALID_HANDLE_VALUE) return false;

    DWORD bytesRead = 0;
    char header[44];
    if (!ReadFile(hFile, header, 44, &bytesRead, NULL) || bytesRead < 44) {
        CloseHandle(hFile);
        return false;
    }

    memcpy(&sound.wfx, header + 20, sizeof(WAVEFORMATEX));
    sound.dataSize = *(DWORD*)(header + 40);

    sound.pAudioData = new BYTE[sound.dataSize];
    ReadFile(hFile, sound.pAudioData, sound.dataSize, &bytesRead, NULL);

    CloseHandle(hFile);
    return true;
}

bool InitXAudio2() {
    CoInitializeEx(NULL, COINIT_MULTITHREADED);

    if (FAILED(XAudio2Create(&g_pXAudio2, 0, XAUDIO2_DEFAULT_PROCESSOR))) return false;

    if (FAILED(g_pXAudio2->CreateMasteringVoice(&g_pMasteringVoice))) return false;

    const char* files[8] = {
        "sounds/move_forward.wav", "sounds/move_backward.wav",
        "sounds/move_left.wav",    "sounds/move_right.wav",
        "sounds/rot_cw.wav",       "sounds/rot_ccw.wav",
        "sounds/scale_up.wav",     "sounds/scale_down.wav"
    };

    for (int i = 0; i < 8; i++) {
        if (LoadWav(files[i], g_sounds[i])) {
            if (FAILED(g_pXAudio2->CreateSourceVoice(&g_pSourceVoices[i], &g_sounds[i].wfx))) {
                return false;
            }
        }
    }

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

    HWND hWnd = CreateWindow("DX_Class", "PGiZ2",
                             WS_OVERLAPPEDWINDOW, 100, 100, 1280, 720,
                             NULL, NULL, hInstance, NULL);

    ShowWindow(hWnd, nCmdShow);

    if (InitD3D(hWnd) && InitXAudio2()) {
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
        if (g_pSourceVoices[i]) g_pSourceVoices[i]->DestroyVoice();
        delete[] g_sounds[i].pAudioData;
    }
    if (g_pMasteringVoice) g_pMasteringVoice->DestroyVoice();
    if (g_pXAudio2) g_pXAudio2->Release();
    CoUninitialize();

    if (g_pIB) g_pIB->Release();
    if (g_pVB) g_pVB->Release();
    if (g_pD3DDevice) g_pD3DDevice->Release();
    if (g_pD3D) g_pD3D->Release();

    return 0;
}