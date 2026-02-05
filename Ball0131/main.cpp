#include <windows.h>

// D3D 사용에 필요한 라이브러리들을 링크합니다.
#pragma comment(lib, "user32")
#pragma comment(lib, "d3d11")
#pragma comment(lib, "d3dcompiler")

// D3D 사용에 필요한 헤더파일들을 포함합니다.
#include <d3d11.h>
#include <d3dcompiler.h>

#include "ImGui/imgui.h"
#include "ImGui/imgui_internal.h"
#include "ImGui/imgui_impl_dx11.h"
#include "imGui/imgui_impl_win32.h"

struct FVertexSimple
{
    float x, y, z;    // Position
    float r, g, b, a; // Color
};

// Structure for a 3D vector
struct FVector
{
    float x, y, z;
    FVector() : x(0), y(0), z(0) {}
    FVector(float v) : x(v), y(v), z(v) {}
    FVector(float x, float y, float z) : x(x), y(y), z(z) {}

    FVector operator+(const FVector& o) const { return { x + o.x, y + o.y, z + o.z }; }
    FVector operator-(const FVector& o) const { return { x - o.x, y - o.y, z - o.z }; }
    FVector operator*(float s) const { return { x * s, y * s, z * s }; }

    float Dot(const FVector& o) const
    {
        return x * o.x + y * o.y + z * o.z;
    }

    float LengthSq() const
    {
        return Dot(*this);
    }

    float Length() const
    {
        return sqrtf(LengthSq());
    }

    FVector Normalize() const
    {
        float len = Length();
        return (len > 0) ? (*this) * (1.0f / len) : FVector(0);
    }
};

struct FVector3
{
    float x, y, z;

    FVector3() : x(0), y(0), z(0) {}
    FVector3(float x, float y, float z) : x(x), y(y), z(z) {}
};

#include "Sphere.h"

class URenderer
{
public:
    // Direct3D 11 장치(Device)와 장치 컨텍스트(Device Context) 및 스왑 체인(Swap Chain)을 관리하기 위한 포인터들
    ID3D11Device* Device = nullptr; // GPU와 통신하기 위한 Direct3D 장치
    ID3D11DeviceContext* DeviceContext = nullptr; // GPU 명령 실행을 담당하는 컨텍스트
    IDXGISwapChain* SwapChain = nullptr; // 프레임 버퍼를 교체하는 데 사용되는 스왑 체인

    // 렌더링에 필요한 리소스 및 상태를 관리하기 위한 변수들
    ID3D11Texture2D* FrameBuffer = nullptr; // 화면 출력용 텍스처
    ID3D11RenderTargetView* FrameBufferRTV = nullptr; // 텍스처를 렌더 타겟으로 사용하는 뷰
    ID3D11RasterizerState* RasterizerState = nullptr; // 래스터라이저 상태(컬링, 채우기 모드 등 정의)
    ID3D11Buffer* ConstantBuffer = nullptr; // 쉐이더에 데이터를 전달하기 위한 상수 버퍼

    FLOAT ClearColor[4] = { 0.025f, 0.025f, 0.025f, 1.0f }; // 화면을 초기화(clear)할 때 사용할 색상 (RGBA)
    D3D11_VIEWPORT ViewportInfo; // 렌더링 영역을 정의하는 뷰포트 정보

    ID3D11VertexShader* SimpleVertexShader;
    ID3D11PixelShader* SimplePixelShader;
    ID3D11InputLayout* SimpleInputLayout;
    unsigned int Stride;

    ID3D11Buffer* SphereVertexBuffer = nullptr;
    UINT SphereVertexCount = 0;

    struct FConstants
    {
        FVector Offset;
        float Radius;

    };

public:
    // 렌더러 초기화 함수
    void Create(HWND hWindow)
    {
        // Direct3D 장치 및 스왑 체인 생성
        CreateDeviceAndSwapChain(hWindow);

        // 프레임 버퍼 생성
        CreateFrameBuffer();

        // 래스터라이저 상태 생성
        CreateRasterizerState();

        // 깊이 스텐실 버퍼 및 블렌드 상태는 이 코드에서는 다루지 않음
    }

    // Direct3D 장치 및 스왑 체인을 생성하는 함수
    void CreateDeviceAndSwapChain(HWND hWindow)
    {
        // 지원하는 Direct3D 기능 레벨을 정의
        D3D_FEATURE_LEVEL featurelevels[] = { D3D_FEATURE_LEVEL_11_0 };

        // 스왑 체인 설정 구조체 초기화
        DXGI_SWAP_CHAIN_DESC swapchaindesc = {};
        swapchaindesc.BufferDesc.Width = 0; // 창 크기에 맞게 자동으로 설정
        swapchaindesc.BufferDesc.Height = 0; // 창 크기에 맞게 자동으로 설정
        swapchaindesc.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM; // 색상 포맷
        swapchaindesc.SampleDesc.Count = 1; // 멀티 샘플링 비활성화
        swapchaindesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; // 렌더 타겟으로 사용
        swapchaindesc.BufferCount = 2; // 더블 버퍼링
        swapchaindesc.OutputWindow = hWindow; // 렌더링할 창 핸들
        swapchaindesc.Windowed = TRUE; // 창 모드
        swapchaindesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD; // 스왑 방식

        // Direct3D 장치와 스왑 체인을 생성
        D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
            D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_DEBUG,
            featurelevels, ARRAYSIZE(featurelevels), D3D11_SDK_VERSION,
            &swapchaindesc, &SwapChain, &Device, nullptr, &DeviceContext);

        // 생성된 스왑 체인의 정보 가져오기
        SwapChain->GetDesc(&swapchaindesc);

        // 뷰포트 정보 설정
        ViewportInfo = { 0.0f, 0.0f, (float)swapchaindesc.BufferDesc.Width, (float)swapchaindesc.BufferDesc.Height, 0.0f, 1.0f };
    }

    // Direct3D 장치 및 스왑 체인을 해제하는 함수
    void ReleaseDeviceAndSwapChain()
    {
        if (DeviceContext)
        {
            DeviceContext->Flush(); // 남아있는 GPU 명령 실행
        }

        if (SwapChain)
        {
            SwapChain->Release();
            SwapChain = nullptr;
        }

        if (Device)
        {
            Device->Release();
            Device = nullptr;
        }

        if (DeviceContext)
        {
            DeviceContext->Release();
            DeviceContext = nullptr;
        }
    }

    // 프레임 버퍼를 생성하는 함수
    void CreateFrameBuffer()
    {
        // 스왑 체인으로부터 백 버퍼 텍스처 가져오기
        SwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&FrameBuffer);

        // 렌더 타겟 뷰 생성
        D3D11_RENDER_TARGET_VIEW_DESC framebufferRTVdesc = {};
        framebufferRTVdesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM_SRGB; // 색상 포맷
        framebufferRTVdesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D; // 2D 텍스처

        Device->CreateRenderTargetView(FrameBuffer, &framebufferRTVdesc, &FrameBufferRTV);
    }

    // 프레임 버퍼를 해제하는 함수
    void ReleaseFrameBuffer()
    {
        if (FrameBuffer)
        {
            FrameBuffer->Release();
            FrameBuffer = nullptr;
        }

        if (FrameBufferRTV)
        {
            FrameBufferRTV->Release();
            FrameBufferRTV = nullptr;
        }
    }

    // 래스터라이저 상태를 생성하는 함수
    void CreateRasterizerState()
    {
        D3D11_RASTERIZER_DESC rasterizerdesc = {};
        rasterizerdesc.FillMode = D3D11_FILL_SOLID; // 채우기 모드
        rasterizerdesc.CullMode = D3D11_CULL_BACK; // 백 페이스 컬링

        Device->CreateRasterizerState(&rasterizerdesc, &RasterizerState);
    }

    // 래스터라이저 상태를 해제하는 함수
    void ReleaseRasterizerState()
    {
        if (RasterizerState)
        {
            RasterizerState->Release();
            RasterizerState = nullptr;
        }
    }

    // 렌더러에 사용된 모든 리소스를 해제하는 함수
    void Release()
    {
        RasterizerState->Release();

        // 렌더 타겟을 초기화
        DeviceContext->OMSetRenderTargets(0, nullptr, nullptr);

        ReleaseFrameBuffer();
        ReleaseDeviceAndSwapChain();
        ReleaseShader();
        ReleaseSphereBuffer();
        ReleaseConstantBuffer();
    }

    // 스왑 체인의 백 버퍼와 프론트 버퍼를 교체하여 화면에 출력
    void SwapBuffer()
    {
        SwapChain->Present(1, 0); // 1: VSync 활성화
    }

    void CreateShader()
    {
        ID3DBlob* vertexshaderCSO;
        ID3DBlob* pixelshaderCSO;

        D3DCompileFromFile(L"ShaderW0.hlsl", nullptr, nullptr, "mainVS", "vs_5_0", 0, 0, &vertexshaderCSO, nullptr);

        Device->CreateVertexShader(vertexshaderCSO->GetBufferPointer(), vertexshaderCSO->GetBufferSize(), nullptr, &SimpleVertexShader);

        D3DCompileFromFile(L"ShaderW0.hlsl", nullptr, nullptr, "mainPS", "ps_5_0", 0, 0, &pixelshaderCSO, nullptr);

        Device->CreatePixelShader(pixelshaderCSO->GetBufferPointer(), pixelshaderCSO->GetBufferSize(), nullptr, &SimplePixelShader);

        D3D11_INPUT_ELEMENT_DESC layout[] =
        {
            { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
            { "COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        };

        Device->CreateInputLayout(layout, ARRAYSIZE(layout), vertexshaderCSO->GetBufferPointer(), vertexshaderCSO->GetBufferSize(), &SimpleInputLayout);

        Stride = sizeof(FVertexSimple);

        vertexshaderCSO->Release();
        pixelshaderCSO->Release();
    }

    void ReleaseShader()
    {
        if (SimpleInputLayout)
        {
            SimpleInputLayout->Release();
            SimpleInputLayout = nullptr;
        }

        if (SimplePixelShader)
        {
            SimplePixelShader->Release();
            SimplePixelShader = nullptr;
        }

        if (SimpleVertexShader)
        {
            SimpleVertexShader->Release();
            SimpleVertexShader = nullptr;
        }
    }

    void Prepare()
    {
        DeviceContext->ClearRenderTargetView(FrameBufferRTV, ClearColor);

        DeviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

        DeviceContext->RSSetViewports(1, &ViewportInfo);
        DeviceContext->RSSetState(RasterizerState);

        DeviceContext->OMSetRenderTargets(1, &FrameBufferRTV, nullptr);
        DeviceContext->OMSetBlendState(nullptr, nullptr, 0xffffffff);
    }

    void PrepareShader()
    {
        DeviceContext->VSSetShader(SimpleVertexShader, nullptr, 0);
        DeviceContext->PSSetShader(SimplePixelShader, nullptr, 0);
        DeviceContext->IASetInputLayout(SimpleInputLayout);

        //여기에 추가하세요.
        // 버텍스 쉐이더에 상수 버퍼를 설정합니다.
        if (ConstantBuffer)
        {
            DeviceContext->VSSetConstantBuffers(0, 1, &ConstantBuffer);
        }
    }

    void RenderPrimitive(ID3D11Buffer* pBuffer, UINT numVertices)
    {
        UINT offset = 0;
        DeviceContext->IASetVertexBuffers(0, 1, &pBuffer, &Stride, &offset);

        DeviceContext->Draw(numVertices, 0);
    }

    ID3D11Buffer* CreateVertexBuffer(FVertexSimple* vertices, UINT byteWidth)
    {
        // 2. Create a vertex buffer
        D3D11_BUFFER_DESC vertexbufferdesc = {};
        vertexbufferdesc.ByteWidth = byteWidth;
        vertexbufferdesc.Usage = D3D11_USAGE_IMMUTABLE; // will never be updated 
        vertexbufferdesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;

        D3D11_SUBRESOURCE_DATA vertexbufferSRD = { vertices };

        ID3D11Buffer* vertexBuffer;

        Device->CreateBuffer(&vertexbufferdesc, &vertexbufferSRD, &vertexBuffer);

        return vertexBuffer;
    }

    void ReleaseVertexBuffer(ID3D11Buffer* vertexBuffer)
    {
        vertexBuffer->Release();
    }

    void CreateConstantBuffer()
    {
        D3D11_BUFFER_DESC cbDesc = {};
        cbDesc.ByteWidth = sizeof(FConstants); // 16바이트여야 함
        cbDesc.Usage = D3D11_USAGE_DYNAMIC;
        cbDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        cbDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

        Device->CreateBuffer(&cbDesc, nullptr, &ConstantBuffer);
    }

    void ReleaseConstantBuffer()
    {
        if (ConstantBuffer)
        {
            ConstantBuffer->Release();
            ConstantBuffer = nullptr;
        }
    }

    void UpdateConstant(FVector Offset, float Radius)
    {
        if (ConstantBuffer)
        {
            D3D11_MAPPED_SUBRESOURCE constantbufferMSR;
            DeviceContext->Map(ConstantBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &constantbufferMSR);

            FConstants* constants = (FConstants*)constantbufferMSR.pData;
            constants->Offset = Offset;
            constants->Radius = Radius; // 셰이더로 반지름 전달

            DeviceContext->Unmap(ConstantBuffer, 0);
        }
    }

    void CreateSphereBuffer() {
        SphereVertexCount = SPHERE_VERTEX_COUNT;

        SphereVertexBuffer = CreateVertexBuffer(
            sphere_vertices,
            sizeof(FVertexSimple) * SphereVertexCount
        );
    }

    void ReleaseSphereBuffer() {
        ReleaseVertexBuffer(SphereVertexBuffer);
    }
};

class UPrimitive
{
public:
    virtual void Update(float t) = 0;
    virtual void Render(URenderer& renderer) = 0;
    virtual bool Collision(UPrimitive* other) = 0;
    virtual void D(const FVector3& v) = 0;
    virtual ~UPrimitive() {}
};

class UBall : public UPrimitive
{
public:
    FVector Location;
    FVector Velocity;
    float Radius;
    float Mass;

    static int TotalNumBalls;

    UBall()
    {
        Radius = 0.05f;
        Mass = 1.0f;
        TotalNumBalls++;
    }

    ~UBall()
    {
        TotalNumBalls--;
    }

    // Update : 이동 및 벽 충돌
    void Update(float dt) override
    {
        Location = Location + Velocity * dt;

        // 벽과의 충돌 (화면 경계 -1.0 ~ 1.0)

        if (Location.x - Radius < -1.0f) {
            Location.x = -1.0f + Radius;
            Velocity.x *= -1.0f;
        }
        if (Location.x + Radius > 1.0f) {
            Location.x = 1.0f - Radius;
            Velocity.x *= -1.0f;
        }
        if (Location.y - Radius < -1.0f) {
            Location.y = -1.0f + Radius;
            Velocity.y *= -1.0f;
        }
        if (Location.y + Radius > 1.0f) {
            Location.y = 1.0f - Radius;
            Velocity.y *= -1.0f;
        }
    }

    // Render
    void Render(URenderer& renderer) override
    {
        renderer.UpdateConstant(Location, Radius);
        renderer.RenderPrimitive(
            renderer.SphereVertexBuffer,
            renderer.SphereVertexCount
        );
    }

    // Collision: 공 끼리 탄성 충돌
    bool Collision(UPrimitive* other) override
    {
        UBall* o = dynamic_cast<UBall*>(other);
        if (!o) return false;

        FVector delta = Location - o->Location;
        float distSq = delta.LengthSq();
        float minContextDist = Radius + o->Radius;

        if (distSq > minContextDist * minContextDist) return false;

        // 실제 거리 계산
        float dist = sqrtf(distSq);
        FVector n = delta.Normalize();

        // 위치 보정 (Penetration Resolution) - 공끼리 겹침 방지
        float overlap = minContextDist - dist;
        FVector separation = n * (overlap * 0.5f);
        Location = Location + separation;
        o->Location = o->Location - separation;

        // 탄성 충돌 후 속도 계산
        FVector relVel = Velocity - o->Velocity;
        float velAlongNormal = relVel.Dot(n);

        // 이미 멀어지고 있다면 무시
        if (velAlongNormal > 0) return true;

        float e = 0.7f; // 탄성 계수 조절
        float j = -(1 + e) * velAlongNormal;
        j /= (1 / Mass + 1 / o->Mass);  // 충격량 계산 공식

        FVector impulse = n * j;
        Velocity = Velocity + impulse * (1 / Mass);
        o->Velocity = o->Velocity - impulse * (1 / o->Mass);

        return true;
    }

    void D(const FVector3& v) override
    {
        Location = FVector(v.x, v.y, v.z);
    }
};

int UBall::TotalNumBalls = 0;
UPrimitive** PrimitiveList = nullptr;
int PrimitiveCount = 0;

// 공 추가
void AddBall()
{
    UPrimitive** newList = new UPrimitive * [PrimitiveCount + 1];
    for (int i = 0; i < PrimitiveCount; ++i)
        newList[i] = PrimitiveList[i];

    UBall* ball = new UBall();

    ball->Radius = 0.03f + (rand() % 70) * 0.001f;
    ball->Mass = ball->Radius * 10.0f;
    ball->Location = FVector(((rand() % 200) - 100) * 0.008f, ((rand() % 200) - 100) * 0.008f, 0.0f);
    ball->Velocity = FVector(((rand() % 100) - 50) * 0.01f, ((rand() % 100) - 50) * 0.01f, 0.0f);

    newList[PrimitiveCount] = ball;
    delete[] PrimitiveList;
    PrimitiveList = newList;
    PrimitiveCount++;
}

// 공 제거
void RemoveBall()
{
    if (PrimitiveCount <= 0) return;

    int removeIndex = rand() % PrimitiveCount;
    delete PrimitiveList[removeIndex];

    UPrimitive** newList = nullptr;
    if (PrimitiveCount - 1 > 0)
    {
        newList = new UPrimitive * [PrimitiveCount - 1];
        int idx = 0;
        for (int i = 0; i < PrimitiveCount; ++i)
        {
            if (i == removeIndex) continue;
            newList[idx++] = PrimitiveList[i];
        }
    }

    delete[] PrimitiveList;
    PrimitiveList = newList;
    PrimitiveCount--;
}


extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (ImGui_ImplWin32_WndProcHandler(hWnd, message, wParam, lParam))
    {
        return true;
    }

    switch (message)
    {
    case WM_DESTROY:
        // Signal that the app should quit
        PostQuitMessage(0);
        break;
    default:
        return DefWindowProc(hWnd, message, wParam, lParam);
    }

    return 0;
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nShowCmd)
{
	// 윈도우 클래스 이름
	WCHAR WindowClass[] = L"JungleWindowClass";

	// 윈도우 타이틀바에 표시될 이름
	WCHAR Title[] = L"Game Tech Lab";

	// 각종 메시지를 처리할 함수인 WndProc의 함수 포인터를 WindowClass 구조체에 넣는다.
	WNDCLASSW wndclass = { 0, WndProc, 0, 0, 0, 0, 0, 0, 0, WindowClass };

	// 윈도우 클래스 등록
	RegisterClassW(&wndclass);

	// 1024 x 1024 크기에 윈도우 생성
	HWND hWnd = CreateWindowExW(0, WindowClass, Title, WS_POPUP | WS_VISIBLE | WS_OVERLAPPEDWINDOW,
		CW_USEDEFAULT, CW_USEDEFAULT, 1024, 1024,
		nullptr, nullptr, hInstance, nullptr);



    URenderer renderer;
    renderer.Create(hWnd);
    renderer.CreateShader();
    renderer.CreateConstantBuffer();
    renderer.CreateSphereBuffer();

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui_ImplWin32_Init(hWnd);
    ImGui_ImplDX11_Init(renderer.Device, renderer.DeviceContext);

    bool bUseGravity = false;
    int desiredCount = 1;

    AddBall();

    bool isLoop = true;

    // 고정밀 타이머 변수 설정
    LARGE_INTEGER frequency;
    QueryPerformanceFrequency(&frequency); // 초당 틱 수 가져오기

    LARGE_INTEGER lastTime, currentTime;
    QueryPerformanceCounter(&lastTime);

    float targetFrameTime = 1.0f / 60.0f; // 목표 프레임 시간 (60 FPS)
    float dt = 0.0f;

    while (isLoop)
    {

        QueryPerformanceCounter(&currentTime);
        dt = (float)(currentTime.QuadPart - lastTime.QuadPart) / frequency.QuadPart;

        MSG msg;
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
            if (msg.message == WM_QUIT)
                isLoop = false;
        }

        if (dt >= targetFrameTime)
        {
            lastTime = currentTime;

            FVector gravityVec(0.0f, -2.0f, 0.0f); // 중력 가속도

            // 모든 공 속도 만큼 이동
            for (int i = 0; i < PrimitiveCount; ++i)
            {
                UBall* b = (UBall*)PrimitiveList[i];
                if (bUseGravity)
                    b->Velocity = b->Velocity + gravityVec * targetFrameTime;
                b->Update(targetFrameTime);
            }

            // 모든 공 서로 충돌 체크
            for (int i = 0; i < PrimitiveCount; ++i)
                for (int j = i + 1; j < PrimitiveCount; ++j)
                    PrimitiveList[i]->Collision(PrimitiveList[j]);

            renderer.Prepare();
            renderer.PrepareShader();

            // 모든 공 렌더링
            for (int i = 0; i < PrimitiveCount; ++i)
                PrimitiveList[i]->Render(renderer);

            ImGui_ImplDX11_NewFrame();
            ImGui_ImplWin32_NewFrame();
            ImGui::NewFrame();

            // ImGui UI 구현
            ImGui::Begin("Physics Control");

            // 공의 개수 조절 UI
            if (ImGui::Button("-")) desiredCount--;
            ImGui::SameLine();
            if (ImGui::Button("+")) desiredCount++;
            ImGui::SameLine();
            ImGui::InputInt("Ball Count", &desiredCount);

            if (desiredCount < 1) desiredCount = 1; // 최소 1개 유지

            // 중력 체크박스
            ImGui::Checkbox("Enable Gravity", &bUseGravity);

            // 실시간 개수 반영
            while (PrimitiveCount < desiredCount) AddBall();
            while (PrimitiveCount > desiredCount) RemoveBall();

            ImGui::Text("Total Balls: %d", UBall::TotalNumBalls);
            ImGui::End();

            ImGui::Render();
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

            renderer.SwapBuffer();
        }
        else {
            Sleep(0);
        }
    }

    for (int i = 0; i < PrimitiveCount; ++i)
        delete PrimitiveList[i];
    delete[] PrimitiveList;

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    renderer.Release();
    return 0;
}