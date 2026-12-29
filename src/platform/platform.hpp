#pragma once

#include "../engine/renderer.hpp"

#include <string>

namespace lr {

// Virtual key constants matching Win32 codes (keeps windows.h inside src/platform/).
namespace Key {
constexpr int Left   = 0x25;
constexpr int Up     = 0x26;
constexpr int Right  = 0x27;
constexpr int Down   = 0x28;
constexpr int Space  = 0x20;
constexpr int Enter  = 0x0D;
constexpr int Escape = 0x1B;
constexpr int F2     = 0x71;
constexpr int Num1   = '1';
constexpr int Num2   = '2';
constexpr int Num3   = '3';
constexpr int Num4   = '4';
constexpr int Num5   = '5';
constexpr int Num6   = '6';
constexpr int Num7   = '7';
constexpr int Num8   = '8';
constexpr int A      = 'A';
constexpr int D      = 'D';
constexpr int E      = 'E';
constexpr int L      = 'L';
constexpr int M      = 'M';
constexpr int P      = 'P';
constexpr int R      = 'R';
constexpr int S      = 'S';
constexpr int W      = 'W';
constexpr int X      = 'X';
constexpr int Z      = 'Z';
} // namespace Key

struct Input {
    bool raw[256] = {};
    bool now[256] = {};
    bool prev[256] = {};

    int rawMouseX = 0;
    int rawMouseY = 0;
    bool rawMouseLeft = false;
    bool rawMouseRight = false;

    int mouseX = 0;
    int mouseY = 0;
    bool mouseInView = false;
    bool mouseLeftDown = false;
    bool mouseLeftPressed = false;
    bool mouseRightDown = false;
    bool mouseRightPressed = false;

    void clearRaw() {
        for (int i = 0; i < 256; ++i) raw[i] = false;
        rawMouseLeft = false;
        rawMouseRight = false;
    }

    void update() {
        for (int i = 0; i < 256; ++i) {
            prev[i] = now[i];
            now[i] = raw[i];
        }
        bool prevL = mouseLeftDown;
        bool prevR = mouseRightDown;
        mouseLeftDown = rawMouseLeft;
        mouseRightDown = rawMouseRight;
        mouseLeftPressed = mouseLeftDown && !prevL;
        mouseRightPressed = mouseRightDown && !prevR;
    }

    bool down(int k) const { return (k >= 0 && k < 256) ? now[k] : false; }
    bool pressed(int k) const { return (k >= 0 && k < 256) ? (now[k] && !prev[k]) : false; }
    bool released(int k) const { return (k >= 0 && k < 256) ? (!now[k] && prev[k]) : false; }
};

class Window {
public:
    Window();
    ~Window();

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    bool create(const char* title, int clientW, int clientH, std::string& error);
    void pumpMessages();
    void present(const Screen& s);
    void updateMouseCoords();
    void setTitle(const std::string& title);
    void requestClose();
    void sleepMs(unsigned int ms) const;

    bool isRunning() const { return running_; }
    Input& input() { return input_; }
    const Input& input() const { return input_; }

    double nowSeconds() const;
    static std::string getExeDir();
    static void showErrorBox(const std::string& title, const std::string& message);

private:
    void computeViewport(int cw, int ch);
    long long handleMessage(void* hwndPtr, unsigned int msg, unsigned long long wParam, long long lParam);

    void* hwnd_ = nullptr;
    bool running_ = false;
    Input input_;
    int viewX_ = 0;
    int viewY_ = 0;
    int viewW_ = SCREEN_W;
    int viewH_ = SCREEN_H;
    double qpcInvFreq_ = 0.0;
    long long qpcStart_ = 0;

    static Window* active_;
    friend long long __stdcall windowProcTrampoline(void*, unsigned int, unsigned long long, long long);
};

} // namespace lr
