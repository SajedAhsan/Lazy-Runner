#include "game.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace lr {

namespace {

constexpr float GRAVITY = 900.0f;
constexpr float JUMP_VEL = -320.0f;
constexpr float RUN_SPEED = 100.0f;
constexpr float RUN_ACCEL = 900.0f;
constexpr float MAX_FALL = 400.0f;
constexpr float COYOTE_TIME = 0.10f;
constexpr float JUMP_BUFFER = 0.10f;
constexpr float ENEMY_SPEED = 36.0f;
constexpr int START_LIVES = 3;
constexpr int NUM_CAMPAIGN_LEVELS = 3;
constexpr int NUM_ENDLESS_CHUNKS = 12;

std::string formatTime(float seconds) {
    int totalHundredths = (int)(seconds * 100.0f + 0.5f);
    int secs = totalHundredths / 100;
    int hund = totalHundredths % 100;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%d.%02ds", secs, hund);
    return buf;
}

std::string formatInt(int v) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%d", v);
    return buf;
}

uint32_t lerpColor(uint32_t a, uint32_t b, float t) {
    t = clampVal(t, 0.0f, 1.0f);
    int ar = (int)((a >> 16) & 0xFFu), ag = (int)((a >> 8) & 0xFFu), ab = (int)(a & 0xFFu);
    int br = (int)((b >> 16) & 0xFFu), bg = (int)((b >> 8) & 0xFFu), bb = (int)(b & 0xFFu);
    uint32_t r = (uint32_t)(ar + (br - ar) * t + 0.5f);
    uint32_t g = (uint32_t)(ag + (bg - ag) * t + 0.5f);
    uint32_t bl = (uint32_t)(ab + (bb - ab) * t + 0.5f);
    return (r << 16) | (g << 8) | bl;
}

void drawHillBand(Screen& s, float scrollX, int baseY, int amp, int period, uint32_t color) {
    int start = (int)std::floor(scrollX);
    for (int x = 0; x < s.w; ++x) {
        float wx = (float)(x + start);
        float h1 = std::sin(wx * (2.0f * (float)PI / (float)period)) * (float)amp;
        float h2 = std::sin(wx * (2.0f * (float)PI / (float)(period / 2 + 17)) + 1.3f) * (float)(amp / 3);
        int topY = baseY - (int)(h1 + h2 + amp * 0.5f);
        if (topY < 0) topY = 0;
        if (topY < s.h) {
            fillRect(s, x, topY, 1, s.h - topY, color);
        }
    }
}

void drawCloud(Screen& s, int x, int y, int w, uint32_t mainColor, uint32_t shadeColor) {
    fillRect(s, x + 4, y, w - 8, 5, mainColor);
    fillRect(s, x, y + 3, w, 6, mainColor);
    fillRect(s, x + 2, y + 8, w - 4, 2, shadeColor);
}

} // namespace

Game::Game(AssetStore& store, AudioMixer& audio)
    : store_(store), audio_(audio), rng_(133742u) {}

bool Game::loadImageAsset(const std::string& relPath, Image& out, std::string& error) {
    std::vector<uint8_t> bytes;
    if (!store_.loadBytes(relPath, bytes, error)) return false;
    return loadBmp24FromMemory(bytes.data(), bytes.size(), out, error, relPath);
}

bool Game::loadSoundAsset(const std::string& relPath, int& outId, std::string& error) {
    std::vector<uint8_t> bytes;
    if (!store_.loadBytes(relPath, bytes, error)) return false;
    WavSound wav;
    if (!loadWav16FromMemory(bytes.data(), bytes.size(), wav, error, AudioMixer::SAMPLE_RATE, relPath)) {
        return false;
    }
    outId = audio_.addSound(std::move(wav));
    return true;
}

bool Game::loadChunks(std::string& error) {
    endlessChunks_.clear();
    for (int i = 1; i <= NUM_ENDLESS_CHUNKS; ++i) {
        char rel[64];
        std::snprintf(rel, sizeof(rel), "levels/chunks/chunk_%02d.txt", i);
        std::string txt;
        if (!store_.loadText(rel, txt, error)) return false;
        Level chunk;
        if (!chunk.loadFromText(txt, error, rel)) return false;
        endlessChunks_.push_back(std::move(chunk));
    }
    return true;
}

bool Game::loadAssets(std::string& error) {
    if (!loadImageAsset("sprites/player.bmp", assets_.player, error)) return false;
    if (!loadImageAsset("sprites/coin.bmp", assets_.coin, error)) return false;
    if (!loadImageAsset("sprites/enemy.bmp", assets_.enemy, error)) return false;
    if (!loadImageAsset("sprites/tiles.bmp", assets_.tiles, error)) return false;

    Image fontImg;
    if (!loadImageAsset("sprites/font.bmp", fontImg, error)) return false;
    if (!assets_.font.loadFromImage(fontImg, error)) return false;

    if (!loadSoundAsset("audio/jump.wav", assets_.sfxJump, error)) return false;
    if (!loadSoundAsset("audio/coin.wav", assets_.sfxCoin, error)) return false;
    if (!loadSoundAsset("audio/stomp.wav", assets_.sfxStomp, error)) return false;
    if (!loadSoundAsset("audio/hurt.wav", assets_.sfxHurt, error)) return false;
    if (!loadSoundAsset("audio/checkpoint.wav", assets_.sfxCheckpoint, error)) return false;
    if (!loadSoundAsset("audio/finish.wav", assets_.sfxFinish, error)) return false;
    if (!loadSoundAsset("audio/select.wav", assets_.sfxSelect, error)) return false;
    if (!loadSoundAsset("audio/music.wav", assets_.musicMain, error)) return false;

    campaignLevels_.clear();
    for (int i = 1; i <= NUM_CAMPAIGN_LEVELS; ++i) {
        char rel[64];
        std::snprintf(rel, sizeof(rel), "levels/level%d.txt", i);
        std::string txt;
        if (!store_.loadText(rel, txt, error)) return false;
        Level lv;
        if (!lv.loadFromText(txt, error, rel)) return false;
        campaignLevels_.push_back(std::move(lv));
    }

    if (!loadChunks(error)) return false;

    // Load custom editor level if available; otherwise initialize a clean starter template.
    std::string customErr;
    std::string customTxt;
    if (store_.loadText("levels/custom.txt", customTxt, customErr)) {
        std::string parseErr;
        if (!editorLevel_.loadFromText(customTxt, parseErr, "levels/custom.txt")) {
            editorLevel_.initBlank(48, 12);
        }
    } else {
        editorLevel_.initBlank(48, 12);
    }

    loadSaveData();
    audio_.playMusic(assets_.musicMain, 0.28f);

    // Seed RNG with time-like value from nothing risky (std::random_device may be deterministic on MinGW 6.3).
    rng_.seed(2463534242u);
    state_ = GameState::Menu;
    return true;
}

void Game::loadSaveData() {
    std::string path = store_.baseDir() + "/../save.txt";
    std::ifstream in(path);
    if (!in) return;
    std::string key;
    while (in >> key) {
        if (key == "best_time_1") in >> save_.bestTimes[0];
        else if (key == "best_time_2") in >> save_.bestTimes[1];
        else if (key == "best_time_3") in >> save_.bestTimes[2];
        else if (key == "endless_meters") in >> save_.bestEndlessMeters;
        else if (key == "endless_score") in >> save_.bestEndlessScore;
    }
}

void Game::writeSaveData() const {
    std::string path = store_.baseDir() + "/../save.txt";
    std::ofstream out(path, std::ios::out | std::ios::trunc);
    if (!out) return;
    out << "best_time_1 " << save_.bestTimes[0] << '\n';
    out << "best_time_2 " << save_.bestTimes[1] << '\n';
    out << "best_time_3 " << save_.bestTimes[2] << '\n';
    out << "endless_meters " << save_.bestEndlessMeters << '\n';
    out << "endless_score " << save_.bestEndlessScore << '\n';
}

void Game::spawnEntitiesFromLevel(const Level& lv, int colOffset, bool setPlayerSpawn) {
    for (int r = 0; r < lv.numRows(); ++r) {
        for (int c = 0; c < lv.numCols(); ++c) {
            char ch = lv.get(c, r);
            float wx = (float)((c + colOffset) * TILE);
            float wy = (float)(r * TILE);

            if (ch == 'P' && setPlayerSpawn) {
                spawnX_ = wx + 2.0f;
                spawnY_ = wy + 1.0f;
                respawnX_ = spawnX_;
                respawnY_ = spawnY_;
            } else if (ch == 'C') {
                Coin coin;
                coin.body.x = wx + 3.0f;
                coin.body.y = wy + 3.0f;
                coin.body.w = 10.0f;
                coin.body.h = 10.0f;
                coin.phase = (float)((c + colOffset) * 0.6f + r * 0.4f);
                coins_.push_back(coin);
                ++totalLevelCoins_;
            } else if (ch == 'E') {
                Enemy e;
                e.body.x = wx + 2.0f;
                e.body.y = wy + 4.0f;
                e.body.w = 12.0f;
                e.body.h = 12.0f;
                e.dir = (((c + colOffset) % 2) == 0) ? -1.0f : 1.0f;
                e.speed = ENEMY_SPEED;
                e.animTime = (float)((c + colOffset) % 5) * 0.1f;
                enemies_.push_back(e);
            } else if (ch == '^') {
                Spike sp;
                sp.drawX = wx;
                sp.drawY = wy;
                sp.body.x = wx + 3.0f;
                sp.body.y = wy + 7.0f;
                sp.body.w = 10.0f;
                sp.body.h = 9.0f;
                spikes_.push_back(sp);
            } else if (ch == 'S') {
                Checkpoint cp;
                cp.body.x = wx + 2.0f;
                cp.body.y = wy;
                cp.body.w = 12.0f;
                cp.body.h = 16.0f;
                cp.spawnX = wx + 2.0f;
                cp.spawnY = wy + 1.0f;
                cp.active = false;
                checkpoints_.push_back(cp);
            } else if (ch == 'F') {
                Finish fn;
                fn.body.x = wx + 2.0f;
                fn.body.y = wy - 16.0f;
                fn.body.w = 12.0f;
                fn.body.h = 32.0f;
                finishes_.push_back(fn);
            }
        }
    }
}

void Game::resetEntitiesForPlay(const Level& lv, const std::string& label) {
    activeLevel_ = lv;
    levelLabel_ = label;

    coins_.clear();
    enemies_.clear();
    spikes_.clear();
    checkpoints_.clear();
    finishes_.clear();
    particles_.clear();
    activeChunks_.clear();

    coinsCollected_ = 0;
    totalLevelCoins_ = 0;
    levelTime_ = 0.0f;
    lives_ = START_LIVES;
    newBest_ = false;
    spawnX_ = 32.0f;
    spawnY_ = 96.0f;
    respawnX_ = spawnX_;
    respawnY_ = spawnY_;

    spawnEntitiesFromLevel(activeLevel_, 0, true);
    player_.reset(spawnX_, spawnY_);
    cam_.reset();

    float maxCamX = std::max(0.0f, activeLevel_.pixelWidth() - (float)SCREEN_W);
    cam_.x = clampVal(player_.body.x - SCREEN_W * 0.4f, 0.0f, maxCamX);
    float maxCamY = std::max(0.0f, activeLevel_.pixelHeight() - (float)SCREEN_H);
    cam_.y = clampVal(player_.body.y - SCREEN_H * 0.55f, 0.0f, maxCamY);
}

void Game::startCampaign(int levelIndex) {
    if (levelIndex < 0 || levelIndex >= (int)campaignLevels_.size()) levelIndex = 0;
    endlessMode_ = false;
    customMode_ = false;
    playingFromEditor_ = false;
    currentLevelIdx_ = levelIndex;
    if (levelIndex == 0) score_ = 0;

    char label[32];
    std::snprintf(label, sizeof(label), "LEVEL %d", levelIndex + 1);
    resetEntitiesForPlay(campaignLevels_[levelIndex], label);
    state_ = GameState::Playing;
    audio_.playSfx(assets_.sfxSelect, 0.65f);
}

void Game::startCustom(bool fromEditor) {
    endlessMode_ = false;
    customMode_ = true;
    playingFromEditor_ = fromEditor;
    score_ = 0;

    if (fromEditor) {
        resetEntitiesForPlay(editorLevel_, "CUSTOM");
    } else {
        std::string txt, err;
        Level lv;
        if (store_.loadText("levels/custom.txt", txt, err) &&
            lv.loadFromText(txt, err, "levels/custom.txt")) {
            editorLevel_ = lv;
            resetEntitiesForPlay(lv, "CUSTOM");
        } else {
            resetEntitiesForPlay(editorLevel_, "CUSTOM");
            showToast("USING BLANK CUSTOM LEVEL");
        }
    }
    state_ = GameState::Playing;
    audio_.playSfx(assets_.sfxSelect, 0.65f);
}

void Game::startEndless() {
    endlessMode_ = true;
    customMode_ = false;
    playingFromEditor_ = false;
    score_ = 0;
    endlessDistancePx_ = 0.0f;
    endlessSpeed_ = 98.0f;
    lastChunkIdx_ = -1;
    rng_.seed((unsigned int)(globalTime_ * 10000.0f) + 12345u);

    Level starter;
    int rows = endlessChunks_.empty() ? 12 : endlessChunks_[0].numRows();
    starter.rows.assign((size_t)rows, std::string(24, '.'));
    for (int c = 0; c < 24; ++c) {
        starter.rows[rows - 3][c] = '#';
        starter.rows[rows - 2][c] = '#';
        starter.rows[rows - 1][c] = '#';
    }
    starter.rows[rows - 4][3] = 'P';
    starter.rows[rows - 5][12] = 'C';
    starter.rows[rows - 5][14] = 'C';
    starter.rows[rows - 5][16] = 'C';
    starter.recomputeWidth();

    resetEntitiesForPlay(starter, "ENDLESS");
    activeChunks_.push_back({ 0, starter.numCols() });

    // Pre-populate chunks well ahead of the camera.
    while (activeLevel_.pixelWidth() < cam_.x + SCREEN_W * 2.5f) {
        appendEndlessChunk();
    }

    state_ = GameState::Playing;
    audio_.playSfx(assets_.sfxSelect, 0.65f);
}

void Game::appendEndlessChunk() {
    if (endlessChunks_.empty()) return;

    std::uniform_int_distribution<int> dist(0, (int)endlessChunks_.size() - 1);
    int idx = dist(rng_);
    if (endlessChunks_.size() > 1 && idx == lastChunkIdx_) {
        idx = (idx + 1) % (int)endlessChunks_.size();
    }
    lastChunkIdx_ = idx;

    const Level& chunk = endlessChunks_[idx];
    int startCol = activeLevel_.numCols();
    int chunkCols = chunk.numCols();
    int targetRows = activeLevel_.numRows();

    for (int r = 0; r < targetRows; ++r) {
        if ((int)activeLevel_.rows[r].size() < startCol) {
            activeLevel_.rows[r].resize((size_t)startCol, '.');
        }
        std::string seg(chunkCols, '.');
        for (int c = 0; c < chunkCols; ++c) {
            char ch = (r < chunk.numRows()) ? chunk.get(c, r) : '.';
            // Filter out P and F in endless mode.
            if (ch == 'P' || ch == 'F') ch = '.';
            seg[c] = ch;
        }
        activeLevel_.rows[r] += seg;
    }
    activeLevel_.recomputeWidth();

    spawnEntitiesFromLevel(chunk, startCol, false);
    activeChunks_.push_back({ startCol, chunkCols });
}

void Game::pruneEndlessChunks() {
    if (activeChunks_.size() <= 2) return;

    while (activeChunks_.size() > 2) {
        const ActiveChunk& first = activeChunks_.front();
        float endPx = (float)((first.startCol + first.cols) * TILE);
        if (endPx >= cam_.x - 240.0f) break;

        int shiftCols = first.cols;
        float shiftPx = (float)(shiftCols * TILE);

        for (auto& row : activeLevel_.rows) {
            if ((int)row.size() >= shiftCols) {
                row.erase(0, (size_t)shiftCols);
            } else {
                row.clear();
            }
        }
        activeLevel_.recomputeWidth();

        activeChunks_.erase(activeChunks_.begin());
        for (auto& ch : activeChunks_) ch.startCol -= shiftCols;

        player_.body.x -= shiftPx;
        player_.prevX -= shiftPx;
        spawnX_ -= shiftPx;
        respawnX_ -= shiftPx;
        cam_.x -= shiftPx;

        for (auto& c : coins_) {
            c.body.x -= shiftPx;
            if (c.body.x + c.body.w < -64.0f) c.dead = true;
        }
        for (auto& e : enemies_) {
            e.body.x -= shiftPx;
            if (e.body.x + e.body.w < -64.0f) e.dead = true;
        }
        for (auto& sp : spikes_) {
            sp.drawX -= shiftPx;
            sp.body.x -= shiftPx;
        }
        spikes_.erase(std::remove_if(spikes_.begin(), spikes_.end(),
            [](const Spike& sp) { return sp.drawX + TILE < -64.0f; }), spikes_.end());
        for (auto& cp : checkpoints_) {
            cp.body.x -= shiftPx;
            cp.spawnX -= shiftPx;
        }
        for (auto& p : particles_) {
            p.x -= shiftPx;
        }
    }
}

void Game::enterEditor() {
    endlessMode_ = false;
    playingFromEditor_ = false;
    editorCamX_ = 0.0f;
    editorCamY_ = 0.0f;
    if (editorLevel_.numRows() == 0) {
        editorLevel_.initBlank(48, 12);
    }
    state_ = GameState::Editor;
    audio_.playSfx(assets_.sfxSelect, 0.65f);
}

void Game::restartCurrentMode() {
    if (endlessMode_) {
        startEndless();
    } else if (customMode_) {
        startCustom(playingFromEditor_);
    } else {
        startCampaign(currentLevelIdx_);
    }
}

void Game::showToast(const std::string& msg, float duration) {
    toastText_ = msg;
    toastTimer_ = duration;
}

void Game::spawnBurst(float x, float y, int count, uint32_t color, float speed,
                      bool useGravity, int size) {
    std::uniform_real_distribution<float> angDist(0.0f, 2.0f * (float)PI);
    std::uniform_real_distribution<float> spdDist(0.35f, 1.0f);
    std::uniform_real_distribution<float> lifeDist(0.20f, 0.48f);

    for (int i = 0; i < count; ++i) {
        Particle p;
        float a = angDist(rng_);
        float sp = speed * spdDist(rng_);
        p.x = x;
        p.y = y;
        p.vx = std::cos(a) * sp;
        p.vy = std::sin(a) * sp - (useGravity ? 55.0f : 0.0f);
        p.maxLife = lifeDist(rng_);
        p.life = p.maxLife;
        p.color = color;
        p.gravity = useGravity;
        p.size = size;
        particles_.push_back(p);
    }
}

void Game::update(const Input& input, float dt) {
    globalTime_ += dt;
    if (toastTimer_ > 0.0f) {
        toastTimer_ -= dt;
        if (toastTimer_ < 0.0f) toastTimer_ = 0.0f;
    }

    if (input.pressed(Key::M)) {
        audio_.setMuted(!audio_.isMuted());
        showToast(audio_.isMuted() ? "SOUND OFF" : "SOUND ON", 1.0f);
    }

    switch (state_) {
        case GameState::Menu:          updateMenu(input, dt); break;
        case GameState::Playing:       updatePlaying(input, dt); break;
        case GameState::Paused:        updatePaused(input); break;
        case GameState::LevelComplete: updateLevelComplete(input); break;
        case GameState::GameOver:      updateGameOver(input); break;
        case GameState::Victory:       updateVictory(input); break;
        case GameState::Editor:        updateEditor(input, dt); break;
    }
}

void Game::updateMenu(const Input& input, float dt) {
    menuScroll_ += 24.0f * dt;
    const int itemCount = 6;

    if (input.pressed(Key::Up) || input.pressed(Key::W)) {
        menuIndex_ = (menuIndex_ + itemCount - 1) % itemCount;
        audio_.playSfx(assets_.sfxSelect, 0.4f);
    }
    if (input.pressed(Key::Down) || input.pressed(Key::S)) {
        menuIndex_ = (menuIndex_ + 1) % itemCount;
        audio_.playSfx(assets_.sfxSelect, 0.4f);
    }
    if (input.pressed(Key::Enter) || input.pressed(Key::Space)) {
        if (menuIndex_ == 0) startCampaign(0);
        else if (menuIndex_ == 1) startEndless();
        else if (menuIndex_ == 2) enterEditor();
        else if (menuIndex_ == 3) startCustom(false);
        else if (menuIndex_ == 4) {
            audio_.setMuted(!audio_.isMuted());
            audio_.playSfx(assets_.sfxSelect, 0.55f);
        } else if (menuIndex_ == 5) {
            quitRequested_ = true;
        }
    }
    if (input.pressed(Key::Escape)) {
        quitRequested_ = true;
    }
}

void Game::updatePlaying(const Input& input, float dt) {
    if (input.pressed(Key::Escape) || input.pressed(Key::P)) {
        pauseIndex_ = 0;
        state_ = GameState::Paused;
        audio_.playSfx(assets_.sfxSelect, 0.45f);
        return;
    }
    if (input.pressed(Key::R)) {
        restartCurrentMode();
        return;
    }

    levelTime_ += dt;
    updatePlayer(input, dt);
    updateEnemies(dt);
    updateInteractions(dt);
    updateParticles(dt);

    if (endlessMode_) {
        while (activeLevel_.pixelWidth() < cam_.x + SCREEN_W * 2.5f) {
            appendEndlessChunk();
        }
        pruneEndlessChunks();
    }

    updateCamera(dt);

    // Mark-and-sweep cleanup after update loops (never erase while iterating).
    coins_.erase(std::remove_if(coins_.begin(), coins_.end(),
        [](const Coin& c) { return c.dead; }), coins_.end());
    enemies_.erase(std::remove_if(enemies_.begin(), enemies_.end(),
        [](const Enemy& e) { return e.dead; }), enemies_.end());
    particles_.erase(std::remove_if(particles_.begin(), particles_.end(),
        [](const Particle& p) { return p.life <= 0.0f; }), particles_.end());
}

void Game::updatePlayer(const Input& input, float dt) {
    player_.prevX = player_.body.x;
    player_.prevY = player_.body.y;
    player_.wasOnGround = player_.body.onGround;

    if (player_.invulnTimer > 0.0f) {
        player_.invulnTimer -= dt;
        if (player_.invulnTimer < 0.0f) player_.invulnTimer = 0.0f;
    }

    float targetVx = 0.0f;
    if (endlessMode_) {
        endlessSpeed_ = std::min(98.0f + levelTime_ * 2.2f, 185.0f);
        targetVx = endlessSpeed_;
        player_.facing = 1;
    } else {
        float dir = 0.0f;
        if (input.down(Key::Left) || input.down(Key::A)) dir -= 1.0f;
        if (input.down(Key::Right) || input.down(Key::D)) dir += 1.0f;
        if (dir < 0.0f) player_.facing = -1;
        else if (dir > 0.0f) player_.facing = 1;
        targetVx = dir * RUN_SPEED;
    }

    float change = RUN_ACCEL * dt;
    player_.body.vx += clampVal(targetVx - player_.body.vx, -change, change);

    bool jumpPressed = input.pressed(Key::Space) || input.pressed(Key::Up) ||
                       input.pressed(Key::W) || input.pressed(Key::Z);
    bool jumpReleased = input.released(Key::Space) || input.released(Key::Up) ||
                        input.released(Key::W) || input.released(Key::Z);

    player_.coyote = player_.body.onGround ? COYOTE_TIME : (player_.coyote - dt);
    player_.buffer = jumpPressed ? JUMP_BUFFER : (player_.buffer - dt);

    if (player_.buffer > 0.0f && player_.coyote > 0.0f) {
        player_.body.vy = JUMP_VEL;
        player_.body.onGround = false;
        player_.buffer = 0.0f;
        player_.coyote = 0.0f;
        spawnBurst(player_.body.x + player_.body.w * 0.5f,
                   player_.body.y + player_.body.h, 5, 0x00DCE6F0u, 45.0f, true, 2);
        audio_.playSfx(assets_.sfxJump, 0.55f);
    }

    if (jumpReleased && player_.body.vy < 0.0f) {
        player_.body.vy *= 0.5f;
    }

    player_.body.vy = std::min(player_.body.vy + GRAVITY * dt, MAX_FALL);

    moveX(player_.body, activeLevel_, dt);
    moveY(player_.body, activeLevel_, dt);

    if (!player_.wasOnGround && player_.body.onGround) {
        spawnBurst(player_.body.x + player_.body.w * 0.5f,
                   player_.body.y + player_.body.h, 4, 0x00CBD6DFu, 38.0f, true, 2);
    }

    // In endless mode, auto-hop slightly if pushed hard against a low 1-tile wall? No, keep manual jumping fair!
    // Track forward progress distance in endless mode.
    if (endlessMode_) {
        float dx = player_.body.x - player_.prevX;
        if (dx > 0.0f) {
            endlessDistancePx_ += dx;
        }
    }

    player_.animTime += dt;

    // Falling below map counts as death.
    if (player_.body.y > activeLevel_.pixelHeight() + 24.0f) {
        hurtPlayer(true);
    }
}

void Game::updateEnemies(float dt) {
    for (auto& e : enemies_) {
        if (e.dead) continue;
        e.animTime += dt;
        e.body.vx = e.dir * e.speed;
        e.body.vy = std::min(e.body.vy + GRAVITY * dt, MAX_FALL);

        float oldVx = e.body.vx;
        moveX(e.body, activeLevel_, dt);
        if (e.body.vx == 0.0f && oldVx != 0.0f) {
            e.dir = -e.dir;
        }

        moveY(e.body, activeLevel_, dt);

        // Turn around at ledges while walking on ground.
        if (e.body.onGround) {
            float probeX = (e.dir > 0.0f) ? (e.body.x + e.body.w + 1.0f) : (e.body.x - 1.0f);
            int aheadCol = (int)std::floor(probeX / (float)TILE);
            int belowRow = (int)std::floor((e.body.y + e.body.h + 2.0f) / (float)TILE);
            if (!activeLevel_.solid(aheadCol, belowRow)) {
                e.dir = -e.dir;
            }
        }

        if (e.body.y > activeLevel_.pixelHeight() + 32.0f) {
            e.dead = true;
        }
    }
}

void Game::updateInteractions(float /*dt*/) {
    // Coins
    for (auto& c : coins_) {
        if (c.dead) continue;
        if (overlap(player_.body, c.body)) {
            c.dead = true;
            ++coinsCollected_;
            score_ += 50;
            spawnBurst(c.body.x + c.body.w * 0.5f, c.body.y + c.body.h * 0.5f,
                       6, 0x00FFE156u, 70.0f, false, 2);
            audio_.playSfx(assets_.sfxCoin, 0.70f);
        }
    }

    // Checkpoints
    for (auto& cp : checkpoints_) {
        if (!cp.active && overlap(player_.body, cp.body)) {
            cp.active = true;
            respawnX_ = cp.spawnX;
            respawnY_ = cp.spawnY;
            spawnBurst(cp.body.x + cp.body.w * 0.5f, cp.body.y + 4.0f,
                       10, 0x0052FF9Au, 80.0f, true, 2);
            audio_.playSfx(assets_.sfxCheckpoint, 0.75f);
            showToast("CHECKPOINT!", 1.2f);
        }
    }

    // Enemies (stomp vs side hit)
    float prevBottom = player_.prevY + player_.body.h;
    for (auto& e : enemies_) {
        if (e.dead) continue;
        if (!overlap(player_.body, e.body)) continue;

        bool isStomp = (player_.body.vy > 0.0f) && (prevBottom <= e.body.y + 7.0f);
        if (isStomp) {
            e.dead = true;
            player_.body.vy = -245.0f;
            player_.coyote = 0.0f;
            score_ += 100;
            cam_.addShake(2.5f, 0.14f);
            spawnBurst(e.body.x + e.body.w * 0.5f, e.body.y + e.body.h * 0.5f,
                       10, 0x00FF5E6Cu, 95.0f, true, 2);
            audio_.playSfx(assets_.sfxStomp, 0.80f);
        } else {
            hurtPlayer(false);
            return;
        }
    }

    // Spikes
    for (const auto& sp : spikes_) {
        if (overlap(player_.body, sp.body)) {
            hurtPlayer(false);
            return;
        }
    }

    // Finish flag (campaign & custom)
    if (!endlessMode_) {
        for (const auto& fn : finishes_) {
            if (overlap(player_.body, fn.body)) {
                audio_.playSfx(assets_.sfxFinish, 0.80f);
                spawnBurst(fn.body.x + fn.body.w * 0.5f, fn.body.y + 8.0f,
                           18, 0x00FFE156u, 110.0f, true, 2);
                newBest_ = false;
                if (!customMode_ && currentLevelIdx_ >= 0 && currentLevelIdx_ < 3) {
                    if (save_.bestTimes[currentLevelIdx_] <= 0.0f ||
                        levelTime_ < save_.bestTimes[currentLevelIdx_]) {
                        save_.bestTimes[currentLevelIdx_] = levelTime_;
                        newBest_ = true;
                        writeSaveData();
                    }
                }
                if (!customMode_ && currentLevelIdx_ + 1 >= (int)campaignLevels_.size()) {
                    state_ = GameState::Victory;
                } else {
                    state_ = GameState::LevelComplete;
                }
                return;
            }
        }
    }
}

void Game::hurtPlayer(bool isPit) {
    if (!isPit && player_.invulnTimer > 0.0f) return;

    --lives_;
    cam_.addShake(4.0f, 0.25f);
    spawnBurst(player_.body.x + player_.body.w * 0.5f, player_.body.y + player_.body.h * 0.5f,
               14, 0x00FF4A5Au, 105.0f, true, 2);
    audio_.playSfx(assets_.sfxHurt, 0.80f);

    if (lives_ <= 0) {
        if (endlessMode_) {
            int meters = (int)(endlessDistancePx_ / (float)TILE);
            newBest_ = false;
            if (meters > save_.bestEndlessMeters) {
                save_.bestEndlessMeters = meters;
                newBest_ = true;
            }
            if (score_ > save_.bestEndlessScore) {
                save_.bestEndlessScore = score_;
                newBest_ = true;
            }
            if (newBest_) writeSaveData();
        }
        state_ = GameState::GameOver;
        return;
    }

    if (endlessMode_) {
        if (isPit) {
            // Find nearest solid floor ahead so the player resumes cleanly on a platform.
            int startCol = std::max(0, (int)std::floor(player_.body.x / (float)TILE));
            float rescueX = player_.body.x;
            float rescueY = 32.0f;
            bool found = false;
            for (int c = startCol; c < activeLevel_.numCols() && !found; ++c) {
                for (int r = 1; r < activeLevel_.numRows(); ++r) {
                    if (activeLevel_.solid(c, r) && !activeLevel_.solid(c, r - 1)) {
                        rescueX = (float)(c * TILE) + 2.0f;
                        rescueY = (float)((r - 1) * TILE) + 1.0f;
                        found = true;
                        break;
                    }
                }
            }
            player_.body.x = rescueX;
            player_.body.y = rescueY;
            player_.prevX = rescueX;
            player_.prevY = rescueY;
            player_.body.vy = -120.0f;
        } else {
            player_.body.vy = -210.0f;
        }
        player_.invulnTimer = 1.4f;
    } else {
        player_.body.x = respawnX_;
        player_.body.y = respawnY_;
        player_.prevX = respawnX_;
        player_.prevY = respawnY_;
        player_.body.vx = 0.0f;
        player_.body.vy = 0.0f;
        player_.coyote = 0.0f;
        player_.buffer = 0.0f;
        player_.invulnTimer = 1.2f;
    }
}

void Game::updateParticles(float dt) {
    for (auto& p : particles_) {
        p.life -= dt;
        if (p.gravity) p.vy += 360.0f * dt;
        p.x += p.vx * dt;
        p.y += p.vy * dt;
    }
}

void Game::updateCamera(float dt) {
    float lookAhead = endlessMode_ ? 0.28f : ((player_.facing > 0) ? 0.38f : 0.56f);
    float targetX = player_.body.x - (float)SCREEN_W * lookAhead;
    cam_.x += (targetX - cam_.x) * std::min(8.0f * dt, 1.0f);
    float maxCamX = std::max(0.0f, activeLevel_.pixelWidth() - (float)SCREEN_W);
    cam_.x = clampVal(cam_.x, 0.0f, maxCamX);

    float targetY = player_.body.y - (float)SCREEN_H * 0.58f;
    cam_.y += (targetY - cam_.y) * std::min(6.0f * dt, 1.0f);
    float maxCamY = std::max(0.0f, activeLevel_.pixelHeight() - (float)SCREEN_H);
    cam_.y = clampVal(cam_.y, 0.0f, maxCamY);

    if (cam_.shakeTimer > 0.0f) {
        cam_.shakeTimer -= dt;
        if (cam_.shakeTimer <= 0.0f) {
            cam_.shakeTimer = 0.0f;
            cam_.shakeMag = 0.0f;
        }
    }
}

void Game::updatePaused(const Input& input) {
    const int itemCount = 4;
    if (input.pressed(Key::Escape) || input.pressed(Key::P)) {
        state_ = GameState::Playing;
        audio_.playSfx(assets_.sfxSelect, 0.4f);
        return;
    }
    if (input.pressed(Key::Up) || input.pressed(Key::W)) {
        pauseIndex_ = (pauseIndex_ + itemCount - 1) % itemCount;
        audio_.playSfx(assets_.sfxSelect, 0.4f);
    }
    if (input.pressed(Key::Down) || input.pressed(Key::S)) {
        pauseIndex_ = (pauseIndex_ + 1) % itemCount;
        audio_.playSfx(assets_.sfxSelect, 0.4f);
    }
    if (input.pressed(Key::Enter) || input.pressed(Key::Space)) {
        if (pauseIndex_ == 0) state_ = GameState::Playing;
        else if (pauseIndex_ == 1) restartCurrentMode();
        else if (pauseIndex_ == 2) audio_.setMuted(!audio_.isMuted());
        else if (pauseIndex_ == 3) {
            if (playingFromEditor_) enterEditor();
            else state_ = GameState::Menu;
        }
        audio_.playSfx(assets_.sfxSelect, 0.55f);
    }
}

void Game::updateLevelComplete(const Input& input) {
    if (input.pressed(Key::Enter) || input.pressed(Key::Space)) {
        if (playingFromEditor_) {
            enterEditor();
        } else if (customMode_) {
            state_ = GameState::Menu;
        } else {
            startCampaign(currentLevelIdx_ + 1);
        }
    } else if (input.pressed(Key::R)) {
        restartCurrentMode();
    } else if (input.pressed(Key::Escape)) {
        if (playingFromEditor_) enterEditor();
        else state_ = GameState::Menu;
    }
}

void Game::updateGameOver(const Input& input) {
    if (input.pressed(Key::Enter) || input.pressed(Key::Space) || input.pressed(Key::R)) {
        restartCurrentMode();
    } else if (input.pressed(Key::Escape)) {
        if (playingFromEditor_) enterEditor();
        else state_ = GameState::Menu;
    }
}

void Game::updateVictory(const Input& input) {
    if (input.pressed(Key::Enter) || input.pressed(Key::Space)) {
        startCampaign(0);
    } else if (input.pressed(Key::Escape)) {
        state_ = GameState::Menu;
    }
}

char Game::editorTileChar(int slot) const {
    switch (slot) {
        case 1: return '#';
        case 2: return '.';
        case 3: return 'P';
        case 4: return 'C';
        case 5: return 'E';
        case 6: return '^';
        case 7: return 'F';
        case 8: return 'S';
        default: return '#';
    }
}

const char* Game::editorTileName(int slot) const {
    switch (slot) {
        case 1: return "SOLID";
        case 2: return "EMPTY";
        case 3: return "PLAYER";
        case 4: return "COIN";
        case 5: return "ENEMY";
        case 6: return "SPIKE";
        case 7: return "FINISH";
        case 8: return "CKPT";
        default: return "SOLID";
    }
}

void Game::updateEditor(const Input& input, float dt) {
    if (input.pressed(Key::Escape)) {
        state_ = GameState::Menu;
        audio_.playSfx(assets_.sfxSelect, 0.45f);
        return;
    }

    if (input.pressed(Key::Num1)) editorBrush_ = 1;
    if (input.pressed(Key::Num2)) editorBrush_ = 2;
    if (input.pressed(Key::Num3)) editorBrush_ = 3;
    if (input.pressed(Key::Num4)) editorBrush_ = 4;
    if (input.pressed(Key::Num5)) editorBrush_ = 5;
    if (input.pressed(Key::Num6)) editorBrush_ = 6;
    if (input.pressed(Key::Num7)) editorBrush_ = 7;
    if (input.pressed(Key::Num8)) editorBrush_ = 8;

    float panSpeed = 160.0f;
    if (input.down(Key::Left) || input.down(Key::A)) editorCamX_ -= panSpeed * dt;
    if (input.down(Key::Right) || input.down(Key::D)) editorCamX_ += panSpeed * dt;

    float maxCamX = std::max(0.0f, editorLevel_.pixelWidth() - (float)SCREEN_W);
    editorCamX_ = clampVal(editorCamX_, 0.0f, maxCamX);
    float maxCamY = std::max(0.0f, editorLevel_.pixelHeight() - (float)SCREEN_H);
    editorCamY_ = clampVal(editorCamY_, 0.0f, maxCamY);

    if (input.pressed(Key::S)) {
        std::string err;
        std::string path = store_.baseDir() + "/levels/custom.txt";
        if (editorLevel_.saveToFile(path, err)) {
            showToast("SAVED CUSTOM.TXT", 1.5f);
            audio_.playSfx(assets_.sfxCheckpoint, 0.6f);
        } else {
            showToast("SAVE FAILED", 1.8f);
        }
    }
    if (input.pressed(Key::L)) {
        std::string txt, err;
        if (store_.loadText("levels/custom.txt", txt, err) &&
            editorLevel_.loadFromText(txt, err, "levels/custom.txt")) {
            showToast("LOADED CUSTOM.TXT", 1.5f);
            audio_.playSfx(assets_.sfxCoin, 0.55f);
        } else {
            showToast("LOAD FAILED", 1.8f);
        }
    }
    if (input.pressed(Key::P) || input.pressed(Key::Enter)) {
        startCustom(true);
        return;
    }

    hoverCol_ = -1;
    hoverRow_ = -1;
    if (input.mouseInView) {
        int wx = input.mouseX + (int)editorCamX_;
        int wy = input.mouseY + (int)editorCamY_;
        int c = wx / TILE;
        int r = wy / TILE;
        if (c >= 0 && c < editorLevel_.numCols() && r >= 0 && r < editorLevel_.numRows()) {
            hoverCol_ = c;
            hoverRow_ = r;
            if (input.mouseLeftDown) {
                char ch = editorTileChar(editorBrush_);
                if (ch == 'P') {
                    for (int rr = 0; rr < editorLevel_.numRows(); ++rr) {
                        for (int cc = 0; cc < editorLevel_.numCols(); ++cc) {
                            if (editorLevel_.get(cc, rr) == 'P') editorLevel_.set(cc, rr, '.');
                        }
                    }
                }
                editorLevel_.set(c, r, ch);
            } else if (input.mouseRightDown) {
                editorLevel_.set(c, r, '.');
            }
        }
    }
}

int Game::currentTheme() const {
    if (state_ == GameState::Menu) return 0;
    if (state_ == GameState::Editor) return 0;
    if (endlessMode_) return ((int)(endlessDistancePx_ / 1200.0f)) % 3;
    if (customMode_) return 0;
    return currentLevelIdx_ % 3;
}

void Game::renderBackground(Screen& s, float camX, int theme) const {
    uint32_t skyTop, skyBot, farHill, midHill, cloudMain, cloudShade, orbColor;
    if (theme == 1) {
        // Warm sunset
        skyTop = 0x00332656u;
        skyBot = 0x00E67E51u;
        farHill = 0x0052315Bu;
        midHill = 0x00312242u;
        cloudMain = 0x00F6AE84u;
        cloudShade = 0x00C66A5Cu;
        orbColor = 0x00FFD275u;
    } else if (theme == 2) {
        // Starlit night
        skyTop = 0x000D1328u;
        skyBot = 0x001E4661u;
        farHill = 0x00182C46u;
        midHill = 0x00101D30u;
        cloudMain = 0x003A5878u;
        cloudShade = 0x00243850u;
        orbColor = 0x00EDF4FFu;
    } else {
        // Bright daytime sky
        skyTop = 0x003A7BD5u;
        skyBot = 0x008ED6FFu;
        farHill = 0x0065A7D1u;
        midHill = 0x004A8F6Eu;
        cloudMain = 0x00FFFFFFu;
        cloudShade = 0x00CBE4F5u;
        orbColor = 0x00FFF1A8u;
    }

    for (int y = 0; y < s.h; ++y) {
        float t = (float)y / (float)(s.h - 1);
        uint32_t rowCol = lerpColor(skyTop, skyBot, t);
        uint32_t* dst = s.pixels.data() + (size_t)y * (size_t)s.w;
        for (int x = 0; x < s.w; ++x) dst[x] = rowCol;
    }

    if (theme == 2) {
        // Twinkling pixel stars.
        for (int i = 0; i < 28; ++i) {
            int sx = ((i * 73 + 19) - (int)(camX * 0.05f)) % s.w;
            if (sx < 0) sx += s.w;
            int sy = (i * 29 + 11) % 88;
            bool bright = ((int)(globalTime_ * 3.0f) + i) % 5 != 0;
            putPixel(s, sx, sy, bright ? 0x00FFFFFFu : 0x007BA0C0u);
        }
    }

    // Sun / moon
    fillRect(s, 250, 22, 18, 18, orbColor);
    fillRect(s, 248, 25, 22, 12, orbColor);
    fillRect(s, 253, 20, 12, 22, orbColor);

    // Drifting clouds (0.2x parallax)
    for (int i = 0; i < 5; ++i) {
        int cw = 30 + (i % 3) * 10;
        int span = s.w + 80;
        int cx = (int)std::floor(i * 92.0f - camX * 0.2f - globalTime_ * 4.0f) % span;
        if (cx < -40) cx += span;
        int cy = 18 + (i % 3) * 16;
        drawCloud(s, cx - 20, cy, cw, cloudMain, cloudShade);
    }

    // Distant mountains and mid hills.
    drawHillBand(s, camX * 0.15f, 128, 20, 180, farHill);
    drawHillBand(s, camX * 0.35f, 146, 14, 130, midHill);
}

void Game::renderWorld(Screen& s, const Level& lv, int shakeX, int shakeY, bool showEntities) const {
    float cx = (state_ == GameState::Editor) ? editorCamX_ : cam_.x;
    float cy = (state_ == GameState::Editor) ? editorCamY_ : cam_.y;
    if (state_ == GameState::Menu) {
        cx = menuScroll_;
        cy = std::max(0.0f, lv.pixelHeight() - (float)SCREEN_H);
    }

    int ox = (int)std::floor(cx) - shakeX;
    int oy = (int)std::floor(cy) - shakeY;

    int startCol = std::max(0, ox / TILE - 1);
    int endCol = std::min(lv.numCols() - 1, (ox + s.w) / TILE + 1);
    int startRow = std::max(0, oy / TILE - 1);
    int endRow = std::min(lv.numRows() - 1, (oy + s.h) / TILE + 1);

    for (int r = startRow; r <= endRow; ++r) {
        for (int c = startCol; c <= endCol; ++c) {
            char ch = lv.get(c, r);
            int dx = c * TILE - ox;
            int dy = r * TILE - oy;

            if (ch == '#') {
                bool exposedTop = (r == 0) || (lv.get(c, r - 1) != '#');
                int tileIdx = exposedTop ? 0 : 1;
                drawSpriteRegion(s, assets_.tiles, tileIdx * TILE, 0, TILE, TILE, dx, dy);
            } else if (!showEntities) {
                if (ch == '^') {
                    drawSpriteRegion(s, assets_.tiles, 2 * TILE, 0, TILE, TILE, dx, dy);
                } else if (ch == 'S') {
                    drawSpriteRegion(s, assets_.tiles, 3 * TILE, 0, TILE, TILE, dx, dy);
                } else if (ch == 'F') {
                    drawSpriteRegion(s, assets_.tiles, 5 * TILE, 0, TILE, TILE, dx, dy);
                } else if (ch == 'C') {
                    int frame = (int)(globalTime_ * 8.0f) % 4;
                    drawSpriteRegion(s, assets_.coin, frame * TILE, 0, TILE, TILE, dx, dy);
                } else if (ch == 'E') {
                    int frame = (int)(globalTime_ * 5.0f) % 2;
                    drawSpriteRegion(s, assets_.enemy, frame * TILE, 0, TILE, TILE, dx, dy);
                } else if (ch == 'P') {
                    drawSpriteRegion(s, assets_.player, 0, 0, TILE, TILE, dx, dy);
                }
            }
        }
    }

    if (!showEntities) return;

    // Spikes
    for (const auto& sp : spikes_) {
        drawSpriteRegion(s, assets_.tiles, 2 * TILE, 0, TILE, TILE,
                         (int)sp.drawX - ox, (int)sp.drawY - oy);
    }

    // Checkpoints
    for (const auto& cp : checkpoints_) {
        int tileIdx = cp.active ? 4 : 3;
        drawSpriteRegion(s, assets_.tiles, tileIdx * TILE, 0, TILE, TILE,
                         (int)cp.spawnX - 2 - ox, (int)cp.body.y - oy);
    }

    // Finish flagpoles + waving pennant
    for (const auto& fn : finishes_) {
        int fx = (int)fn.body.x - 2 - ox;
        int fy = (int)fn.body.y - oy;
        drawSpriteRegion(s, assets_.tiles, 5 * TILE, 0, TILE, TILE, fx, fy + 16);
        // Upper pole & animated pennant
        fillRect(s, fx + 7, fy, 2, 16, 0x00EAEFF5u);
        fillRect(s, fx + 6, fy - 2, 4, 3, 0x00FFE156u);
        int wave = (int)(std::sin(globalTime_ * 7.0f) * 1.5f);
        fillRect(s, fx + 9, fy + 1, 7, 5, 0x002ED573u);
        fillRect(s, fx + 15, fy + 2 + wave, 3, 3, 0x0025B862u);
    }

    // Coins (bobbing + spinning)
    for (const auto& c : coins_) {
        int frame = (int)(globalTime_ * 9.0f + c.phase * 2.0f) % 4;
        int bob = (int)(std::sin(globalTime_ * 4.5f + c.phase) * 2.0f);
        drawSpriteRegion(s, assets_.coin, frame * TILE, 0, TILE, TILE,
                         (int)c.body.x - 3 - ox, (int)c.body.y - 3 + bob - oy);
    }

    // Enemies
    for (const auto& e : enemies_) {
        int frame = (int)(e.animTime * 6.0f) % 2;
        bool flip = (e.dir > 0.0f);
        drawSpriteRegion(s, assets_.enemy, frame * TILE, 0, TILE, TILE,
                         (int)e.body.x - 2 - ox, (int)e.body.y - 4 - oy, flip);
    }

    // Player (blink during invulnerability)
    bool blinkHide = (player_.invulnTimer > 0.0f) && (((int)(player_.invulnTimer * 18.0f) % 2) == 0);
    if (!blinkHide) {
        int frame = 0;
        if (!player_.body.onGround) {
            frame = (player_.body.vy < 0.0f) ? 6 : 7;
        } else if (std::fabs(player_.body.vx) > 8.0f) {
            frame = 2 + ((int)(player_.animTime * 11.0f) % 4);
        } else {
            frame = (int)(player_.animTime * 2.5f) % 2;
        }
        drawSpriteRegion(s, assets_.player, frame * TILE, 0, TILE, TILE,
                         (int)player_.body.x - 2 - ox, (int)player_.body.y - 1 - oy,
                         player_.facing < 0);
    }

    // Particles
    for (const auto& p : particles_) {
        int px = (int)p.x - ox;
        int py = (int)p.y - oy;
        int sz = std::max(1, (int)((float)p.size * (p.life / p.maxLife) + 0.5f));
        fillRect(s, px - sz / 2, py - sz / 2, sz, sz, p.color);
    }
}

void Game::renderHUD(Screen& s) const {
    fillRectAlpha(s, 0, 0, s.w, 16, 0x000B1020u, 175);

    // Lives as crisp small heart/gem pips
    assets_.font.drawText(s, "HP", 5, 4, 0x00FF7B89u);
    for (int i = 0; i < START_LIVES; ++i) {
        uint32_t c = (i < lives_) ? 0x00FF4A5Au : 0x003B3345u;
        fillRect(s, 20 + i * 8, 5, 6, 6, c);
        if (i < lives_) fillRect(s, 21 + i * 8, 6, 2, 2, 0x00FFAAB2u);
    }

    // Coins
    fillRect(s, 52, 5, 5, 6, 0x00FFE156u);
    fillRect(s, 53, 6, 2, 2, 0x00FFFFCCu);
    std::string coinStr = formatInt(coinsCollected_);
    if (!endlessMode_) coinStr += "/" + formatInt(totalLevelCoins_);
    assets_.font.drawText(s, coinStr, 60, 4, 0x00FFE885u);

    if (endlessMode_) {
        int meters = (int)(endlessDistancePx_ / (float)TILE);
        std::string distStr = formatInt(meters) + "M";
        assets_.font.drawCentered(s, distStr, 4, 0x008CF5FFu);
        std::string spdStr = "SPD:" + formatInt((int)endlessSpeed_);
        assets_.font.drawText(s, spdStr, s.w - assets_.font.textWidth(spdStr) - 5, 4, 0x00D8E4F8u);
    } else {
        assets_.font.drawCentered(s, levelLabel_, 4, 0x00FFFFFFu);
        std::string tStr = formatTime(levelTime_);
        assets_.font.drawText(s, tStr, s.w - assets_.font.textWidth(tStr) - 5, 4, 0x00D8E4F8u);
    }

    if (audio_.isMuted()) {
        assets_.font.drawText(s, "MUTE", s.w - 30, s.h - 11, 0x00FF8E8Eu);
    }
}

void Game::renderMenu(Screen& s) const {
    if (!campaignLevels_.empty()) {
        renderWorld(s, campaignLevels_[0], 0, 0, false);
    }
    fillRectAlpha(s, 0, 0, s.w, s.h, 0x000A1024u, 110);

    // Title banner
    fillRectAlpha(s, 56, 18, 208, 30, 0x000D1630u, 190);
    drawRectOutline(s, 56, 18, 208, 30, 0x00FFE156u);
    assets_.font.drawCentered(s, "LAZY RUNNER", 25, 0x00FFE156u);
    assets_.font.drawCentered(s, "C++ / WIN32 EDITION", 36, 0x009AD8FFu);

    const char* items[6] = {
        "PLAY CAMPAIGN",
        "ENDLESS MODE",
        "LEVEL EDITOR",
        "PLAY CUSTOM",
        audio_.isMuted() ? "SOUND: OFF" : "SOUND: ON",
        "QUIT"
    };

    fillRectAlpha(s, 84, 58, 152, 82, 0x000D1630u, 190);
    drawRectOutline(s, 84, 58, 152, 82, 0x00537BA8u);

    for (int i = 0; i < 6; ++i) {
        int y = 66 + i * 12;
        bool sel = (i == menuIndex_);
        if (sel) {
            fillRectAlpha(s, 92, y - 2, 136, 11, 0x0032639Eu, 210);
            assets_.font.drawText(s, ">", 97, y, 0x00FFE156u);
        }
        assets_.font.drawCentered(s, items[i], y, sel ? 0x00FFFFFFu : 0x00B8C8DFu);
    }

    // Best records footer
    std::string best = "BEST ENDLESS: " + formatInt(save_.bestEndlessMeters) + "M";
    assets_.font.drawCentered(s, best, 149, 0x00FFE885u);
    assets_.font.drawCentered(s, "ARROWS/WASD:MOVE  SPACE:JUMP  M:MUTE", 164, 0x00CBD9EEu);
}

void Game::renderPauseOverlay(Screen& s) const {
    fillRectAlpha(s, 0, 0, s.w, s.h, 0x00070B18u, 155);
    fillRectAlpha(s, 84, 44, 152, 88, 0x00131C34u, 235);
    drawRectOutline(s, 84, 44, 152, 88, 0x008ED6FFu);
    assets_.font.drawCentered(s, "PAUSED", 52, 0x00FFE156u);

    const char* items[4] = {
        "RESUME",
        "RESTART",
        audio_.isMuted() ? "SOUND: OFF" : "SOUND: ON",
        playingFromEditor_ ? "BACK TO EDITOR" : "EXIT TO MENU"
    };
    for (int i = 0; i < 4; ++i) {
        int y = 70 + i * 14;
        bool sel = (i == pauseIndex_);
        if (sel) {
            fillRectAlpha(s, 96, y - 2, 128, 11, 0x0032639Eu, 220);
        }
        assets_.font.drawCentered(s, items[i], y, sel ? 0x00FFFFFFu : 0x00B8C8DFu);
    }
}

void Game::renderLevelCompleteOverlay(Screen& s) const {
    fillRectAlpha(s, 0, 0, s.w, s.h, 0x00070B18u, 155);
    fillRectAlpha(s, 66, 38, 188, 102, 0x00132234u, 235);
    drawRectOutline(s, 66, 38, 188, 102, 0x0052FF9Au);

    assets_.font.drawCentered(s, "LEVEL CLEAR!", 48, 0x0052FF9Au);
    assets_.font.drawCentered(s, "TIME: " + formatTime(levelTime_), 68, 0x00FFFFFFu);
    assets_.font.drawCentered(s, "COINS: " + formatInt(coinsCollected_) + "/" + formatInt(totalLevelCoins_),
                              80, 0x00FFE156u);
    if (newBest_) {
        assets_.font.drawCentered(s, "NEW BEST TIME!", 95, 0x008CF5FFu);
    } else if (!customMode_ && currentLevelIdx_ >= 0 && currentLevelIdx_ < 3 &&
               save_.bestTimes[currentLevelIdx_] > 0.0f) {
        assets_.font.drawCentered(s, "BEST: " + formatTime(save_.bestTimes[currentLevelIdx_]),
                                  95, 0x00B8C8DFu);
    }

    const char* prompt = playingFromEditor_ ? "ENTER:EDITOR  R:REPLAY" :
                         (customMode_ ? "ENTER:MENU  R:REPLAY" : "ENTER:NEXT  R:REPLAY");
    assets_.font.drawCentered(s, prompt, 118, 0x00D8E4F8u);
}

void Game::renderGameOverOverlay(Screen& s) const {
    fillRectAlpha(s, 0, 0, s.w, s.h, 0x0014060Cu, 165);
    fillRectAlpha(s, 68, 42, 184, 96, 0x0024111Bu, 235);
    drawRectOutline(s, 68, 42, 184, 96, 0x00FF5E6Cu);

    assets_.font.drawCentered(s, "GAME OVER", 52, 0x00FF5E6Cu);
    if (endlessMode_) {
        int meters = (int)(endlessDistancePx_ / (float)TILE);
        assets_.font.drawCentered(s, "DISTANCE: " + formatInt(meters) + "M", 70, 0x008CF5FFu);
        assets_.font.drawCentered(s, "SCORE: " + formatInt(score_), 82, 0x00FFE156u);
        assets_.font.drawCentered(s, newBest_ ? "NEW BEST!" :
            ("BEST: " + formatInt(save_.bestEndlessMeters) + "M"), 96, 0x0052FF9Au);
    } else {
        assets_.font.drawCentered(s, "COINS: " + formatInt(coinsCollected_), 74, 0x00FFE156u);
        assets_.font.drawCentered(s, "TIME: " + formatTime(levelTime_), 88, 0x00FFFFFFu);
    }
    assets_.font.drawCentered(s, "ENTER/R:RETRY  ESC:EXIT", 116, 0x00D8E4F8u);
}

void Game::renderVictoryOverlay(Screen& s) const {
    fillRectAlpha(s, 0, 0, s.w, s.h, 0x00070E1Cu, 165);
    fillRectAlpha(s, 58, 34, 204, 110, 0x00132234u, 235);
    drawRectOutline(s, 58, 34, 204, 110, 0x00FFE156u);

    assets_.font.drawCentered(s, "YOU WIN!", 46, 0x00FFE156u);
    assets_.font.drawCentered(s, "ALL LEVELS COMPLETE", 62, 0x0052FF9Au);
    assets_.font.drawCentered(s, "SCORE: " + formatInt(score_), 80, 0x00FFFFFFu);
    assets_.font.drawCentered(s, "TIME: " + formatTime(levelTime_), 94, 0x008CF5FFu);
    assets_.font.drawCentered(s, "ENTER:PLAY AGAIN  ESC:MENU", 120, 0x00D8E4F8u);
}

void Game::renderEditor(Screen& s) const {
    renderWorld(s, editorLevel_, 0, 0, false);

    // Subtle tile grid overlay
    int ox = (int)std::floor(editorCamX_);
    int oy = (int)std::floor(editorCamY_);
    for (int x = -(ox % TILE); x < s.w; x += TILE) {
        fillRectAlpha(s, x, 16, 1, s.h - 16, 0x00FFFFFFu, 28);
    }
    for (int y = 16 - (oy % TILE); y < s.h; y += TILE) {
        if (y >= 16) fillRectAlpha(s, 0, y, s.w, 1, 0x00FFFFFFu, 28);
    }

    if (hoverCol_ >= 0 && hoverRow_ >= 0) {
        int hx = hoverCol_ * TILE - ox;
        int hy = hoverRow_ * TILE - oy;
        drawRectOutline(s, hx, hy, TILE, TILE, 0x00FFE156u);
    }

    fillRectAlpha(s, 0, 0, s.w, 16, 0x000B1020u, 210);
    std::string left = std::string("EDIT [") + formatInt(editorBrush_) + ":" +
                       editorTileName(editorBrush_) + "]";
    assets_.font.drawText(s, left, 4, 4, 0x00FFE156u);
    assets_.font.drawText(s, "1-8 S:SAVE L:LOAD P:PLAY", s.w - 148, 4, 0x00D8E4F8u);

    fillRectAlpha(s, 0, s.h - 12, s.w, 12, 0x000B1020u, 190);
    assets_.font.drawCentered(s, "LMB:PAINT  RMB:ERASE  A/D:SCROLL  ESC:MENU",
                              s.h - 10, 0x00CBD9EEu, false);
}

void Game::render(Screen& screen) const {
    float bgCam = (state_ == GameState::Menu) ? menuScroll_ :
                  (state_ == GameState::Editor ? editorCamX_ : cam_.x);
    renderBackground(screen, bgCam, currentTheme());

    int shakeX = 0, shakeY = 0;
    if (cam_.shakeTimer > 0.0f && state_ == GameState::Playing) {
        float fade = cam_.shakeTimer / 0.25f;
        float mag = cam_.shakeMag * clampVal(fade, 0.2f, 1.0f);
        shakeX = (int)(std::sin(globalTime_ * 95.0f) * mag);
        shakeY = (int)(std::cos(globalTime_ * 123.0f) * mag);
    }

    if (state_ == GameState::Menu) {
        renderMenu(screen);
    } else if (state_ == GameState::Editor) {
        renderEditor(screen);
    } else {
        renderWorld(screen, activeLevel_, shakeX, shakeY, true);
        renderHUD(screen);
        if (state_ == GameState::Paused) renderPauseOverlay(screen);
        else if (state_ == GameState::LevelComplete) renderLevelCompleteOverlay(screen);
        else if (state_ == GameState::GameOver) renderGameOverOverlay(screen);
        else if (state_ == GameState::Victory) renderVictoryOverlay(screen);
    }

    if (toastTimer_ > 0.0f && !toastText_.empty()) {
        int tw = assets_.font.textWidth(toastText_) + 12;
        int tx = (screen.w - tw) / 2;
        fillRectAlpha(screen, tx, 22, tw, 13, 0x000B1020u, 220);
        drawRectOutline(screen, tx, 22, tw, 13, 0x00FFE156u);
        assets_.font.drawCentered(screen, toastText_, 25, 0x00FFE156u);
    }
}

} // namespace lr
