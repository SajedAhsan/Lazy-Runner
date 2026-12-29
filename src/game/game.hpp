#pragma once

#include "../engine/font.hpp"
#include "../engine/image.hpp"
#include "../engine/pack.hpp"
#include "../engine/renderer.hpp"
#include "../platform/audio.hpp"
#include "../platform/platform.hpp"
#include "entities.hpp"
#include "level.hpp"

#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace lr {

enum class GameState {
    Menu,
    Playing,
    Paused,
    LevelComplete,
    GameOver,
    Victory,
    Editor
};

struct Assets {
    Image player;
    Image coin;
    Image enemy;
    Image tiles;
    BitmapFont font;

    int sfxJump = -1;
    int sfxCoin = -1;
    int sfxStomp = -1;
    int sfxHurt = -1;
    int sfxCheckpoint = -1;
    int sfxFinish = -1;
    int sfxSelect = -1;
    int musicMain = -1;
};

struct SaveData {
    float bestTimes[3] = { 0.0f, 0.0f, 0.0f }; // 0 = unset
    int bestEndlessMeters = 0;
    int bestEndlessScore = 0;
};

class Game {
public:
    Game(AssetStore& store, AudioMixer& audio);

    bool loadAssets(std::string& error);
    void update(const Input& input, float dt);
    void render(Screen& screen) const;

    bool shouldQuit() const { return quitRequested_; }
    void clearQuit() { quitRequested_ = false; }

private:
    bool loadImageAsset(const std::string& relPath, Image& out, std::string& error);
    bool loadSoundAsset(const std::string& relPath, int& outId, std::string& error);
    bool loadChunks(std::string& error);

    void loadSaveData();
    void writeSaveData() const;

    void startCampaign(int levelIndex);
    void startCustom(bool fromEditor);
    void startEndless();
    void enterEditor();
    void restartCurrentMode();

    bool loadLevelIntoPlay(const Level& lv, const std::string& label, std::string& error);
    void spawnEntitiesFromLevel(const Level& lv, int colOffset = 0, bool setPlayerSpawn = true);
    void resetEntitiesForPlay(const Level& lv, const std::string& label);

    void appendEndlessChunk();
    void pruneEndlessChunks();

    void updateMenu(const Input& input, float dt);
    void updatePlaying(const Input& input, float dt);
    void updatePaused(const Input& input);
    void updateLevelComplete(const Input& input);
    void updateGameOver(const Input& input);
    void updateVictory(const Input& input);
    void updateEditor(const Input& input, float dt);

    void updatePlayer(const Input& input, float dt);
    void updateEnemies(float dt);
    void updateInteractions(float dt);
    void updateParticles(float dt);
    void updateCamera(float dt);

    void hurtPlayer(bool isPit);
    void spawnBurst(float x, float y, int count, uint32_t color, float speed, bool useGravity, int size = 2);
    void showToast(const std::string& msg, float duration = 1.6f);

    void renderBackground(Screen& s, float camX, int theme) const;
    void renderWorld(Screen& s, const Level& lv, int shakeX, int shakeY, bool showEntities) const;
    void renderHUD(Screen& s) const;
    void renderMenu(Screen& s) const;
    void renderPauseOverlay(Screen& s) const;
    void renderLevelCompleteOverlay(Screen& s) const;
    void renderGameOverOverlay(Screen& s) const;
    void renderVictoryOverlay(Screen& s) const;
    void renderEditor(Screen& s) const;

    int currentTheme() const;
    char editorTileChar(int slot) const;
    const char* editorTileName(int slot) const;

    AssetStore& store_;
    AudioMixer& audio_;
    Assets assets_;
    SaveData save_;

    GameState state_ = GameState::Menu;
    bool quitRequested_ = false;
    bool endlessMode_ = false;
    bool customMode_ = false;
    bool playingFromEditor_ = false;

    int currentLevelIdx_ = 0;
    std::string levelLabel_;
    std::vector<Level> campaignLevels_;
    std::vector<Level> endlessChunks_;
    Level activeLevel_;
    Level editorLevel_;

    Player player_;
    float spawnX_ = 32.0f;
    float spawnY_ = 96.0f;
    float respawnX_ = 32.0f;
    float respawnY_ = 96.0f;

    std::vector<Coin> coins_;
    std::vector<Enemy> enemies_;
    std::vector<Spike> spikes_;
    std::vector<Checkpoint> checkpoints_;
    std::vector<Finish> finishes_;
    std::vector<Particle> particles_;

    Camera cam_;
    float globalTime_ = 0.0f;
    float levelTime_ = 0.0f;
    float menuScroll_ = 0.0f;
    int menuIndex_ = 0;
    int pauseIndex_ = 0;
    int coinsCollected_ = 0;
    int totalLevelCoins_ = 0;
    int lives_ = 3;
    int score_ = 0;
    bool newBest_ = false;

    // Endless state
    struct ActiveChunk {
        int startCol = 0;
        int cols = 0;
    };
    std::vector<ActiveChunk> activeChunks_;
    float endlessDistancePx_ = 0.0f;
    float endlessSpeed_ = 100.0f;
    int lastChunkIdx_ = -1;
    std::mt19937 rng_;

    // Editor state
    int editorBrush_ = 1; // 1=#, 2=., 3=P, 4=C, 5=E, 6=^, 7=F, 8=S
    float editorCamX_ = 0.0f;
    float editorCamY_ = 0.0f;
    int hoverCol_ = -1;
    int hoverRow_ = -1;
    std::string toastText_;
    float toastTimer_ = 0.0f;
};

} // namespace lr
