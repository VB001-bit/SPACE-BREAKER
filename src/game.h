#pragma once

#include "audio.h"
#include "game_types.h"
#include "renderer.h"

#include <string>
#include <vector>

namespace vb {

class Game {
public:
    Game() = default;

    bool init(HWND hwnd);
    void shutdown();

    void onResize(uint32_t width, uint32_t height);
    Vec2 clientToLogical(float clientX, float clientY) const;

    void update(float dt, const InputState& input);
    void render();

    bool wantsQuit() const { return wantsQuit_; }

private:
    void startNewRun();
    void startWave(int waveNum);
    void updatePlaying(float dt, const InputState& input);
    void updateEnemies(float dt);
    void updateBullets(float dt);
    void updateGems(float dt);
    void updateEffects(float dt);
    void updateStars(float dt);

    void spawnEnemy(EnemyType type, Vec2 pos);
    Vec2 randomEdgeSpawnPos(float margin = 32.0f);
    void damagePlayer(int amount);
    void killEnemy(size_t index, bool allowSplit);
    void triggerNova();

    void spawnParticles(Vec2 pos, Color color, int count, float speedMin, float speedMax, float life = 0.45f, float size = 3.2f);
    void addShockwave(Vec2 pos, float maxRadius, Color color, float life = 0.35f, float thickness = 3.0f);
    void addFloatingText(Vec2 pos, const std::wstring& text, Color color, bool large = false);
    void addScreenShake(float amount);

    void rollUpgradeCards();
    void applyUpgrade(UpgradeId id);

    void loadHighScores();
    void saveHighScores();
    void recordHighScore();

    void renderArenaBackground();
    void renderEntities();
    void renderSpaceship(Vec2 pos, float angle, float speedRatio, Color hullStroke,
                         Color hullFill, bool fullDetail, float alpha = 1.0f);
    void renderAlien(const Enemy& e);
    void renderHud();
    void renderTitleScreen();
    void renderPauseOverlay();
    void renderUpgradeOverlay();
    void renderVictoryOverlay();
    void renderGameOverOverlay();
    void renderCrosshair(Vec2 pos);

    struct RectF {
        float x, y, w, h;
        bool contains(Vec2 p) const {
            return p.x >= x && p.x <= x + w && p.y >= y && p.y <= y + h;
        }
    };

    Renderer renderer_;
    AudioEngine audio_;
    Rng rng_{0x20261206u};

    GameState state_ = GameState::Title;
    bool wantsQuit_ = false;
    float time_ = 0.0f;
    float hitStopTimer_ = 0.0f;
    float shakeIntensity_ = 0.0f;
    Vec2 shakeOffset_{};

    // Arena bounds in logical 1280x720 space
    static constexpr float kArenaLeft = 44.0f;
    static constexpr float kArenaTop = 74.0f;
    static constexpr float kArenaRight = 1236.0f;
    static constexpr float kArenaBottom = 682.0f;

    Player player_{};
    std::vector<Bullet> bullets_;
    std::vector<Enemy> enemies_;
    std::vector<Particle> particles_;
    std::vector<Shockwave> shockwaves_;
    std::vector<Afterimage> afterimages_;
    std::vector<Gem> gems_;
    std::vector<FloatingText> texts_;
    std::vector<Star> stars_;

    static constexpr int kFinalWave = 20;
    int wave_ = 1;
    bool endlessMode_ = false;
    int enemiesToSpawn_ = 0;
    float spawnTimer_ = 0.0f;
    float waveBannerTimer_ = 0.0f;
    float waveClearDelay_ = 0.0f;

    uint64_t score_ = 0;
    int combo_ = 1;
    float comboTimer_ = 0.0f;
    static constexpr float kComboDuration = 3.2f;
    bool newRecord_ = false;

    std::vector<UpgradeCard> currentCards_;
    std::vector<HighScoreEntry> highScores_;
    std::wstring highScorePath_;
    Vec2 lastMousePos_{640.0f, 360.0f};
};

} // namespace vb
