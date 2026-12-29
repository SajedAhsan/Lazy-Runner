#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <vector>

const int W = 320, H = 180;
bool running = true;

struct Screen {
    int w;
    int h;
    std::vector<uint32_t> pixels;

    Screen(int width = W, int height = H)
        : w(width), h(height), pixels(width * height) {}
};

struct Game {
    static constexpr int SQUARE_SIZE = 16;
    static constexpr float SPEED = 60.0f;   // pixels per second
    static constexpr float TRAVEL = 300.0f; // pixels per crossing (5 seconds)

    float x = 0.0f;
    float y = (H - SQUARE_SIZE) * 0.5f;

    void update(float dt) {
        x += SPEED * dt;
        if (x >= TRAVEL) x -= TRAVEL;
    }

    void render(Screen& s) const {
        for (auto& p : s.pixels) p = 0x00203050;

        int x0 = std::max((int)x, 0);
        int y0 = std::max((int)y, 0);
        int x1 = std::min((int)x + SQUARE_SIZE, s.w);
        int y1 = std::min((int)y + SQUARE_SIZE, s.h);
        for (int j = y0; j < y1; ++j) {
            for (int i = x0; i < x1; ++i) {
                s.pixels[j * s.w + i] = 0x00FFFFFF;
            }
        }
    }
};

void pumpMessages() {
    MSG msg;
    while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
}

void present(HWND win, const BITMAPINFO& bi, const Screen& s) {
    RECT r;
    GetClientRect(win, &r);
    if (r.right > 0 && r.bottom > 0) {
        HDC dc = GetDC(win);
        if (dc) {
            StretchDIBits(
                dc, 0, 0, r.right, r.bottom,
                0, 0, s.w, s.h,
                s.pixels.data(), &bi, DIB_RGB_COLORS, SRCCOPY);
            ReleaseDC(win, dc);
        }
    }
}

LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_DESTROY) {
        running = false;
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(h, m, w, l);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int) {
    WNDCLASSA wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.lpszClassName = "Game";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    if (!RegisterClassA(&wc)) return 1;

    HWND win = CreateWindowA(
        "Game", "Runner",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT,
        960, 580,
        nullptr, nullptr, inst, nullptr);
    if (!win) return 1;

    Screen screen;
    Game game;

    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = screen.w;
    bi.bmiHeader.biHeight = -screen.h; // negative: top row first
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    using clk = std::chrono::steady_clock;
    const double STEP = 1.0 / 120.0;
    double acc = 0.0;
    auto last = clk::now();

    while (running) {
        pumpMessages();
        if (!running) break;

        auto now = clk::now();
        acc += std::min(std::chrono::duration<double>(now - last).count(), 0.25);
        last = now;

        while (acc >= STEP) {
            game.update((float)STEP);
            acc -= STEP;
        }

        game.render(screen);
        present(win, bi, screen);
        Sleep(1);
    }
    return 0;
}
