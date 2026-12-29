#define NOMINMAX
#include "platform.hpp"

#include <windows.h>
#include <windowsx.h>
#include <algorithm>
#include <cstdio>

namespace lr {

Window* Window::active_ = nullptr;

long long __stdcall windowProcTrampoline(void* hwndPtr, unsigned int msg,
                                         unsigned long long wParam, long long lParam) {
    if (Window::active_) {
        return Window::active_->handleMessage(hwndPtr, msg, wParam, lParam);
    }
    return (long long)DefWindowProcA((HWND)hwndPtr, msg, (WPARAM)wParam, (LPARAM)lParam);
}

static LRESULT CALLBACK realWndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    return (LRESULT)windowProcTrampoline(h, m, (unsigned long long)w, (long long)l);
}

Window::Window() {
    LARGE_INTEGER freq = {};
    LARGE_INTEGER now = {};
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    qpcInvFreq_ = (freq.QuadPart > 0) ? (1.0 / (double)freq.QuadPart) : 0.0;
    qpcStart_ = now.QuadPart;
}

Window::~Window() {
    if (active_ == this) active_ = nullptr;
    if (hwnd_) {
        DestroyWindow((HWND)hwnd_);
        hwnd_ = nullptr;
    }
}

long long Window::handleMessage(void* hwndPtr, unsigned int msg,
                                unsigned long long wParam, long long lParam) {
    HWND h = (HWND)hwndPtr;
    switch (msg) {
        case WM_DESTROY:
            running_ = false;
            PostQuitMessage(0);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_SYSCOMMAND:
            if ((wParam & 0xFFF0) == SC_KEYMENU) return 0;
            break;
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
            if (wParam < 256) input_.raw[wParam] = true;
            return 0;
        case WM_KEYUP:
        case WM_SYSKEYUP:
            if (wParam < 256) input_.raw[wParam] = false;
            return 0;
        case WM_KILLFOCUS:
            input_.clearRaw();
            return 0;
        case WM_MOUSEMOVE:
            input_.rawMouseX = GET_X_LPARAM((LPARAM)lParam);
            input_.rawMouseY = GET_Y_LPARAM((LPARAM)lParam);
            return 0;
        case WM_LBUTTONDOWN:
            SetCapture(h);
            input_.rawMouseX = GET_X_LPARAM((LPARAM)lParam);
            input_.rawMouseY = GET_Y_LPARAM((LPARAM)lParam);
            input_.rawMouseLeft = true;
            return 0;
        case WM_LBUTTONUP:
            input_.rawMouseX = GET_X_LPARAM((LPARAM)lParam);
            input_.rawMouseY = GET_Y_LPARAM((LPARAM)lParam);
            input_.rawMouseLeft = false;
            if (!input_.rawMouseRight && GetCapture() == h) ReleaseCapture();
            return 0;
        case WM_RBUTTONDOWN:
            SetCapture(h);
            input_.rawMouseX = GET_X_LPARAM((LPARAM)lParam);
            input_.rawMouseY = GET_Y_LPARAM((LPARAM)lParam);
            input_.rawMouseRight = true;
            return 0;
        case WM_RBUTTONUP:
            input_.rawMouseX = GET_X_LPARAM((LPARAM)lParam);
            input_.rawMouseY = GET_Y_LPARAM((LPARAM)lParam);
            input_.rawMouseRight = false;
            if (!input_.rawMouseLeft && GetCapture() == h) ReleaseCapture();
            return 0;
        case WM_SIZE:
            computeViewport((int)LOWORD((LPARAM)lParam), (int)HIWORD((LPARAM)lParam));
            return 0;
        default:
            break;
    }
    return (long long)DefWindowProcA(h, msg, (WPARAM)wParam, (LPARAM)lParam);
}

void Window::computeViewport(int cw, int ch) {
    if (cw <= 0 || ch <= 0) {
        viewX_ = viewY_ = 0;
        viewW_ = viewH_ = 0;
        return;
    }
    double sx = (double)cw / (double)SCREEN_W;
    double sy = (double)ch / (double)SCREEN_H;
    double scale = std::min(sx, sy);
    viewW_ = std::max(1, (int)(SCREEN_W * scale + 0.5));
    viewH_ = std::max(1, (int)(SCREEN_H * scale + 0.5));
    viewX_ = (cw - viewW_) / 2;
    viewY_ = (ch - viewH_) / 2;
}

bool Window::create(const char* title, int clientW, int clientH, std::string& error) {
    HINSTANCE inst = GetModuleHandleA(nullptr);
    WNDCLASSA wc = {};
    wc.lpfnWndProc = realWndProc;
    wc.hInstance = inst;
    wc.lpszClassName = "LazyRunnerWindow";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    if (!RegisterClassA(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        error = "Failed to register Win32 window class.";
        return false;
    }

    DWORD style = WS_OVERLAPPEDWINDOW;
    RECT wr = { 0, 0, clientW, clientH };
    AdjustWindowRect(&wr, style, FALSE);

    active_ = this;
    HWND win = CreateWindowA(
        "LazyRunnerWindow", title,
        style | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT,
        wr.right - wr.left, wr.bottom - wr.top,
        nullptr, nullptr, inst, nullptr);
    if (!win) {
        active_ = nullptr;
        error = "Failed to create Win32 window.";
        return false;
    }

    hwnd_ = win;
    running_ = true;

    RECT cr = {};
    GetClientRect(win, &cr);
    computeViewport(cr.right, cr.bottom);
    return true;
}

void Window::pumpMessages() {
    MSG msg;
    while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            running_ = false;
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
    updateMouseCoords();
}

void Window::updateMouseCoords() {
    if (viewW_ <= 0 || viewH_ <= 0) {
        input_.mouseInView = false;
        return;
    }
    int lx = input_.rawMouseX - viewX_;
    int ly = input_.rawMouseY - viewY_;
    input_.mouseInView = (lx >= 0 && ly >= 0 && lx < viewW_ && ly < viewH_);
    input_.mouseX = (lx * SCREEN_W) / viewW_;
    input_.mouseY = (ly * SCREEN_H) / viewH_;
    if (input_.mouseX < 0) input_.mouseX = 0;
    if (input_.mouseY < 0) input_.mouseY = 0;
    if (input_.mouseX >= SCREEN_W) input_.mouseX = SCREEN_W - 1;
    if (input_.mouseY >= SCREEN_H) input_.mouseY = SCREEN_H - 1;
}

void Window::present(const Screen& s) {
    if (!hwnd_) return;
    HWND win = (HWND)hwnd_;
    RECT r = {};
    GetClientRect(win, &r);
    if (r.right <= 0 || r.bottom <= 0) return;

    computeViewport(r.right, r.bottom);
    if (viewW_ <= 0 || viewH_ <= 0) return;

    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = s.w;
    bi.bmiHeader.biHeight = -s.h; // negative: top row first
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    HDC dc = GetDC(win);
    if (!dc) return;

    HBRUSH black = (HBRUSH)GetStockObject(BLACK_BRUSH);
    if (viewY_ > 0) {
        RECT top = { 0, 0, r.right, viewY_ };
        RECT bot = { 0, viewY_ + viewH_, r.right, r.bottom };
        FillRect(dc, &top, black);
        FillRect(dc, &bot, black);
    }
    if (viewX_ > 0) {
        RECT left = { 0, viewY_, viewX_, viewY_ + viewH_ };
        RECT right = { viewX_ + viewW_, viewY_, r.right, viewY_ + viewH_ };
        FillRect(dc, &left, black);
        FillRect(dc, &right, black);
    }

    SetStretchBltMode(dc, COLORONCOLOR);
    StretchDIBits(
        dc, viewX_, viewY_, viewW_, viewH_,
        0, 0, s.w, s.h,
        s.pixels.data(), &bi, DIB_RGB_COLORS, SRCCOPY);
    ReleaseDC(win, dc);
}

void Window::setTitle(const std::string& title) {
    if (hwnd_) SetWindowTextA((HWND)hwnd_, title.c_str());
}

void Window::requestClose() {
    running_ = false;
    if (hwnd_) PostMessageA((HWND)hwnd_, WM_CLOSE, 0, 0);
}

void Window::sleepMs(unsigned int ms) const {
    Sleep(ms);
}

double Window::nowSeconds() const {
    if (qpcInvFreq_ <= 0.0) return 0.0;
    LARGE_INTEGER now = {};
    QueryPerformanceCounter(&now);
    return (double)(now.QuadPart - qpcStart_) * qpcInvFreq_;
}

std::string Window::getExeDir() {
    char buf[MAX_PATH] = {};
    DWORD len = GetModuleFileNameA(nullptr, buf, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return ".";
    std::string path(buf, len);
    size_t pos = path.find_last_of("\\/");
    return (pos == std::string::npos) ? "." : path.substr(0, pos);
}

void Window::showErrorBox(const std::string& title, const std::string& message) {
    std::fprintf(stderr, "%s: %s\n", title.c_str(), message.c_str());
    MessageBoxA(nullptr, message.c_str(), title.c_str(), MB_OK | MB_ICONERROR);
}

} // namespace lr
