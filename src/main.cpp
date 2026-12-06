#include "game.h"

#include <objbase.h>
#include <windows.h>
#include <windowsx.h>

#include <algorithm>
#include <memory>

namespace {

struct AppContext {
    vb::Game game;
    bool mouseLeftDown = false;
    bool mouseLeftClicked = false;
    bool mouseRightClicked = false;
    bool dashPressed = false;
    bool novaPressed = false;
    bool confirmPressed = false;
    bool pausePressed = false;
    bool mutePressed = false;
    int numberPressed = 0;
    vb::Vec2 mouseLogical{640.0f, 360.0f};
};

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* ctx = reinterpret_cast<AppContext*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

    switch (msg) {
    case WM_SIZE:
        if (ctx && wParam != SIZE_MINIMIZED) {
            ctx->game.onResize(LOWORD(lParam), HIWORD(lParam));
        }
        return 0;

    case WM_MOUSEMOVE:
        if (ctx) {
            ctx->mouseLogical = ctx->game.clientToLogical(
                static_cast<float>(GET_X_LPARAM(lParam)),
                static_cast<float>(GET_Y_LPARAM(lParam)));
        }
        return 0;

    case WM_LBUTTONDOWN:
        if (ctx) {
            ctx->mouseLogical = ctx->game.clientToLogical(
                static_cast<float>(GET_X_LPARAM(lParam)),
                static_cast<float>(GET_Y_LPARAM(lParam)));
            ctx->mouseLeftDown = true;
            ctx->mouseLeftClicked = true;
            SetCapture(hwnd);
        }
        return 0;

    case WM_LBUTTONUP:
        if (ctx) {
            ctx->mouseLeftDown = false;
            ReleaseCapture();
        }
        return 0;

    case WM_RBUTTONDOWN:
        if (ctx) {
            ctx->mouseRightClicked = true;
        }
        return 0;

    case WM_KEYDOWN:
        if (ctx && ((lParam & (1 << 30)) == 0)) {
            switch (wParam) {
            case VK_SHIFT:
            case VK_LSHIFT:
            case VK_RSHIFT:
                ctx->dashPressed = true;
                break;
            case 'Q':
            case 'E':
                ctx->novaPressed = true;
                break;
            case VK_RETURN:
            case 'R':
                ctx->confirmPressed = true;
                break;
            case VK_ESCAPE:
            case 'P':
                ctx->pausePressed = true;
                break;
            case 'M':
                ctx->mutePressed = true;
                break;
            case '1':
                ctx->numberPressed = 1;
                break;
            case '2':
                ctx->numberPressed = 2;
                break;
            case '3':
                ctx->numberPressed = 3;
                break;
            }
        }
        return 0;

    case WM_SETCURSOR:
        if (LOWORD(lParam) == HTCLIENT) {
            SetCursor(nullptr);
            return TRUE;
        }
        break;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

bool isKeyDown(int vk) {
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    const wchar_t* kClassName = L"SpaceBreakerWindowClass";
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    wc.lpszClassName = kClassName;

    if (!RegisterClassExW(&wc)) {
        CoUninitialize();
        return 1;
    }

    RECT wr{0, 0, 1280, 720};
    AdjustWindowRect(&wr, WS_OVERLAPPEDWINDOW, FALSE);

    HWND hwnd = CreateWindowExW(
        0,
        kClassName,
        L"SPACE//BR3AKER",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT,
        wr.right - wr.left,
        wr.bottom - wr.top,
        nullptr, nullptr, hInstance, nullptr);

    if (!hwnd) {
        CoUninitialize();
        return 1;
    }

    auto ctx = std::make_unique<AppContext>();
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(ctx.get()));

    if (!ctx->game.init(hwnd)) {
        MessageBoxW(hwnd, L"Failed to initialize Direct2D renderer.", L"Error", MB_ICONERROR);
        CoUninitialize();
        return 1;
    }

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    LARGE_INTEGER freq{}, prev{}, now{};
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&prev);

    MSG msg{};
    bool running = true;
    while (running) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                running = false;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!running) break;

        QueryPerformanceCounter(&now);
        float dt = static_cast<float>(now.QuadPart - prev.QuadPart) / static_cast<float>(freq.QuadPart);
        prev = now;
        dt = std::min(dt, 0.05f);

        vb::InputState input{};
        if (GetForegroundWindow() == hwnd) {
            input.up = isKeyDown('W') || isKeyDown(VK_UP);
            input.down = isKeyDown('S') || isKeyDown(VK_DOWN);
            input.left = isKeyDown('A') || isKeyDown(VK_LEFT);
            input.right = isKeyDown('D') || isKeyDown(VK_RIGHT);
            input.fire = isKeyDown(VK_SPACE);
        }
        input.mousePos = ctx->mouseLogical;
        input.mouseLeftDown = ctx->mouseLeftDown;
        input.mouseLeftClicked = ctx->mouseLeftClicked;
        input.mouseRightClicked = ctx->mouseRightClicked;
        input.dashPressed = ctx->dashPressed;
        input.novaPressed = ctx->novaPressed;
        input.confirmPressed = ctx->confirmPressed;
        input.pausePressed = ctx->pausePressed;
        input.mutePressed = ctx->mutePressed;
        input.numberPressed = ctx->numberPressed;

        ctx->mouseLeftClicked = false;
        ctx->mouseRightClicked = false;
        ctx->dashPressed = false;
        ctx->novaPressed = false;
        ctx->confirmPressed = false;
        ctx->pausePressed = false;
        ctx->mutePressed = false;
        ctx->numberPressed = 0;

        ctx->game.update(dt, input);
        ctx->game.render();

        if (ctx->game.wantsQuit()) {
            PostQuitMessage(0);
        }

        Sleep(1);
    }

    ctx->game.shutdown();
    ctx.reset();
    CoUninitialize();
    return 0;
}
