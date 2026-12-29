#include "engine/math.hpp"
#include "engine/pack.hpp"
#include "engine/renderer.hpp"
#include "game/game.hpp"
#include "platform/audio.hpp"
#include "platform/platform.hpp"

#include <algorithm>
#include <string>

int main() {
    using namespace lr;

    std::string exeDir = Window::getExeDir();
    std::string assetsDir = exeDir + "/assets";
    AssetStore store(assetsDir);
    store.tryOpenPack(assetsDir + "/assets.pak");

    AudioMixer audio;
    audio.init(); // Gracefully degrades if no audio device is present.

    Game game(store, audio);
    std::string error;
    if (!game.loadAssets(error)) {
        Window::showErrorBox("Lazy Runner - Missing Asset", error);
        audio.shutdown();
        return 1;
    }

    Window window;
    if (!window.create("Lazy Runner", SCREEN_W * 3, SCREEN_H * 3, error)) {
        Window::showErrorBox("Lazy Runner - Window Error", error);
        audio.shutdown();
        return 1;
    }

    Screen screen(SCREEN_W, SCREEN_H);
    double acc = 0.0;
    double last = window.nowSeconds();

    while (window.isRunning()) {
        window.pumpMessages();
        if (!window.isRunning()) break;

        double now = window.nowSeconds();
        double frameDt = now - last;
        if (frameDt < 0.0) frameDt = 0.0;
        acc += std::min(frameDt, MAX_FRAME_DT);
        last = now;

        while (acc >= PHYSICS_STEP) {
            window.input().update();
            game.update(window.input(), (float)PHYSICS_STEP);
            acc -= PHYSICS_STEP;
            if (game.shouldQuit()) {
                window.requestClose();
                break;
            }
        }

        audio.update();
        game.render(screen);
        window.present(screen);
        window.sleepMs(1);
    }

    audio.shutdown();
    return 0;
}
