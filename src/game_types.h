#pragma once

#include "math_utils.h"

#include <cstdint>
#include <string>
#include <vector>

namespace vb {

enum class GameState {
    Title,
    Playing,
    Paused,
    UpgradeChoice,
    Victory,
    GameOver,
};

enum class EnemyType {
    Drifter,
    Dart,
    Spinner,
    Splitter,
    MiniShard,
    PyreMaw,
    PhaseWraith,
    Boss,
};

enum class UpgradeId {
    TwinCannons,
    Overclock,
    HyperVelocity,
    PhaseCapacitors,
    MagneticCore,
    HullPlating,
    NovaDynamo,
};

struct InputState {
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool fire = false;
    bool dashPressed = false;
    bool novaPressed = false;
    bool confirmPressed = false;
    bool pausePressed = false;
    bool mutePressed = false;
    int numberPressed = 0; // 1, 2, 3 for upgrade cards

    Vec2 mousePos{640.0f, 360.0f};
    bool mouseLeftDown = false;
    bool mouseLeftClicked = false;
    bool mouseRightClicked = false;
};

struct Player {
    Vec2 pos{640.0f, 360.0f};
    Vec2 vel{0.0f, 0.0f};
    float angle = 0.0f;
    float radius = 14.0f;

    int hp = 5;
    int maxHp = 5;
    float invulnTimer = 0.0f;
    float hitFlash = 0.0f;

    float fireCooldown = 0.0f;
    float fireInterval = 0.14f;
    int bulletStreams = 1;
    int bulletPierce = 0;
    float bulletSpeed = 760.0f;
    float bulletDamage = 1.0f;

    float dashCooldown = 0.0f;
    float dashMaxCooldown = 1.6f;
    float dashTimer = 0.0f;
    Vec2 dashDir{1.0f, 0.0f};
    bool dashShockwave = false;

    float pickupRadius = 115.0f;
    float novaCharge = 35.0f; // 0..100
    float novaGainMult = 1.0f;
};

struct Bullet {
    Vec2 pos{};
    Vec2 vel{};
    float radius = 4.0f;
    float damage = 1.0f;
    float life = 2.0f;
    float maxLife = 2.0f;
    int pierceLeft = 0;
    bool fromPlayer = true;
    bool isFlame = false;
    Color color{0.2f, 0.95f, 1.0f, 1.0f};
};

struct Enemy {
    EnemyType type = EnemyType::Drifter;
    Vec2 pos{};
    Vec2 vel{};
    float angle = 0.0f;
    float spin = 0.0f;
    float radius = 16.0f;
    float hp = 2.0f;
    float maxHp = 2.0f;
    float speed = 130.0f;
    int scoreValue = 100;

    float aiTimer = 0.0f;
    float aiCooldown = 1.5f;
    int aiState = 0; // e.g., Dart: 0=approach, 1=telegraph, 2=dash
    Vec2 dashTarget{};
    float hitFlash = 0.0f;
    float phase = 0.0f;
};

struct Particle {
    Vec2 pos{};
    Vec2 vel{};
    float life = 0.5f;
    float maxLife = 0.5f;
    float size = 3.0f;
    Color color{};
};

struct Shockwave {
    Vec2 pos{};
    float radius = 10.0f;
    float maxRadius = 120.0f;
    float life = 0.3f;
    float maxLife = 0.3f;
    float thickness = 3.0f;
    Color color{};
};

struct Afterimage {
    Vec2 pos{};
    float angle = 0.0f;
    float life = 0.25f;
    float maxLife = 0.25f;
    Color color{};
};

struct Gem {
    Vec2 pos{};
    Vec2 vel{};
    float life = 12.0f;
    int value = 15;
    float novaAmount = 7.0f;
};

struct FloatingText {
    Vec2 pos{};
    Vec2 vel{0.0f, -35.0f};
    std::wstring text;
    float life = 0.9f;
    float maxLife = 0.9f;
    Color color{};
    bool large = false;
};

struct Star {
    Vec2 pos{};
    float speed = 10.0f;
    float size = 1.5f;
    float alpha = 0.4f;
    float phase = 0.0f;
};

struct UpgradeCard {
    UpgradeId id = UpgradeId::TwinCannons;
    std::wstring title;
    std::wstring subtitle;
    Color accent{};
};

struct HighScoreEntry {
    uint64_t score = 0;
    int wave = 1;
};

} // namespace vb
