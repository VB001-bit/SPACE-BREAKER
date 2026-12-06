#include "game.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace vb {

namespace {

constexpr Color kBgColor{0.024f, 0.031f, 0.068f, 1.0f};
constexpr Color kCyan{0.18f, 0.94f, 1.0f, 1.0f};
constexpr Color kMagenta{1.0f, 0.22f, 0.68f, 1.0f};
constexpr Color kOrange{1.0f, 0.58f, 0.14f, 1.0f};
constexpr Color kViolet{0.68f, 0.34f, 1.0f, 1.0f};
constexpr Color kLime{0.34f, 1.0f, 0.45f, 1.0f};
constexpr Color kGold{1.0f, 0.85f, 0.22f, 1.0f};
constexpr Color kCrimson{1.0f, 0.20f, 0.28f, 1.0f};
constexpr Color kWhite{0.96f, 0.98f, 1.0f, 1.0f};
constexpr Color kMutedText{0.62f, 0.70f, 0.84f, 1.0f};

std::wstring formatScore(uint64_t val) {
    std::wstring raw = std::to_wstring(val);
    std::wstring out;
    int count = 0;
    for (auto it = raw.rbegin(); it != raw.rend(); ++it) {
        if (count > 0 && count % 3 == 0) {
            out.push_back(L',');
        }
        out.push_back(*it);
        ++count;
    }
    std::reverse(out.begin(), out.end());
    return out;
}

} // namespace

bool Game::init(HWND hwnd) {
    if (!renderer_.init(hwnd)) {
        return false;
    }
    audio_.init();

    // Determine high score file path beside executable
    wchar_t exePath[MAX_PATH]{};
    DWORD len = GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    std::wstring dir(exePath, len);
    size_t slash = dir.find_last_of(L"\\/");
    if (slash != std::wstring::npos) {
        dir = dir.substr(0, slash + 1);
    } else {
        dir.clear();
    }
    highScorePath_ = dir + L"space_breaker_scores.dat";
    loadHighScores();

    stars_.clear();
    stars_.reserve(90);
    for (int i = 0; i < 90; ++i) {
        Star s{};
        s.pos = {rng_.range(0.0f, Renderer::kLogicalWidth), rng_.range(0.0f, Renderer::kLogicalHeight)};
        s.speed = rng_.range(8.0f, 34.0f);
        s.size = rng_.range(1.0f, 2.4f);
        s.alpha = rng_.range(0.18f, 0.65f);
        s.phase = rng_.range(0.0f, kTwoPi);
        stars_.push_back(s);
    }

    state_ = GameState::Title;
    return true;
}

void Game::shutdown() {
    audio_.shutdown();
}

void Game::onResize(uint32_t width, uint32_t height) {
    renderer_.resize(width, height);
}

Vec2 Game::clientToLogical(float clientX, float clientY) const {
    return renderer_.clientToLogical(clientX, clientY);
}

void Game::startNewRun() {
    player_ = Player{};
    player_.pos = {
        (kArenaLeft + kArenaRight) * 0.5f,
        (kArenaTop + kArenaBottom) * 0.5f,
    };

    bullets_.clear();
    enemies_.clear();
    particles_.clear();
    shockwaves_.clear();
    afterimages_.clear();
    gems_.clear();
    texts_.clear();

    score_ = 0;
    combo_ = 1;
    comboTimer_ = 0.0f;
    newRecord_ = false;
    endlessMode_ = false;
    hitStopTimer_ = 0.0f;
    shakeIntensity_ = 0.0f;

    startWave(1);
    state_ = GameState::Playing;
    addShockwave(player_.pos, 160.0f, kCyan, 0.45f, 3.0f);
}

void Game::startWave(int waveNum) {
    wave_ = waveNum;
    waveBannerTimer_ = 2.0f;
    waveClearDelay_ = 0.0f;
    spawnTimer_ = 0.45f;

    if (wave_ % 5 == 0) {
        // Boss wave every 5 rounds (Wave 20 is the Final Boss showdown)
        spawnEnemy(EnemyType::Boss, {(kArenaLeft + kArenaRight) * 0.5f, kArenaTop + 90.0f});
        enemiesToSpawn_ = 3 + wave_ / 3;
        if (!endlessMode_ && wave_ == kFinalWave) {
            addFloatingText({640.0f, 180.0f}, L"FINAL BOSS // THE UNBLINKING OVERLORD", kGold, true);
        } else {
            addFloatingText({640.0f, 180.0f}, L"DREADNOUGHT DETECTED", kCrimson, true);
        }
    } else {
        enemiesToSpawn_ = 5 + wave_ * 2;
        std::wstring label = endlessMode_ ? (L"ENDLESS WAVE " + std::to_wstring(wave_))
                                          : (L"WAVE " + std::to_wstring(wave_) + L" / " + std::to_wstring(kFinalWave));
        addFloatingText({640.0f, 180.0f}, label, endlessMode_ ? kGold : kCyan, true);
    }
}

void Game::update(float dt, const InputState& input) {
    lastMousePos_ = input.mousePos;
    time_ += dt;

    if (input.mutePressed) {
        audio_.toggleMute();
    }

    updateStars(dt);

    // Decay screen shake
    if (shakeIntensity_ > 0.01f) {
        float angle = rng_.range(0.0f, kTwoPi);
        shakeOffset_ = Vec2::fromAngle(angle) * shakeIntensity_;
        shakeIntensity_ = std::max(0.0f, shakeIntensity_ - dt * 42.0f);
    } else {
        shakeIntensity_ = 0.0f;
        shakeOffset_ = {0.0f, 0.0f};
    }

    switch (state_) {
    case GameState::Title: {
        updateEffects(dt);
        RectF playBtn{500.0f, 535.0f, 280.0f, 58.0f};
        RectF muteBtn{1110.0f, 22.0f, 140.0f, 36.0f};
        if (input.mouseLeftClicked && muteBtn.contains(input.mousePos)) {
            audio_.toggleMute();
            audio_.play(SoundId::MenuClick);
        } else if (input.confirmPressed || (input.mouseLeftClicked && playBtn.contains(input.mousePos))) {
            audio_.play(SoundId::MenuClick);
            startNewRun();
        }
        break;
    }

    case GameState::Playing:
        if (input.pausePressed) {
            state_ = GameState::Paused;
            audio_.play(SoundId::MenuClick);
            break;
        }
        if (hitStopTimer_ > 0.0f) {
            hitStopTimer_ -= dt;
            updateEffects(dt * 0.25f);
            break;
        }
        updatePlaying(dt, input);
        break;

    case GameState::Paused: {
        RectF resumeBtn{510.0f, 300.0f, 260.0f, 50.0f};
        RectF restartBtn{510.0f, 366.0f, 260.0f, 50.0f};
        RectF titleBtn{510.0f, 432.0f, 260.0f, 50.0f};
        if (input.pausePressed || input.confirmPressed ||
            (input.mouseLeftClicked && resumeBtn.contains(input.mousePos))) {
            audio_.play(SoundId::MenuClick);
            state_ = GameState::Playing;
        } else if (input.mouseLeftClicked && restartBtn.contains(input.mousePos)) {
            audio_.play(SoundId::MenuClick);
            startNewRun();
        } else if (input.mouseLeftClicked && titleBtn.contains(input.mousePos)) {
            audio_.play(SoundId::MenuClick);
            state_ = GameState::Title;
        }
        break;
    }

    case GameState::UpgradeChoice: {
        updateEffects(dt);
        int picked = -1;
        if (input.numberPressed >= 1 && input.numberPressed <= 3) {
            picked = input.numberPressed - 1;
        } else if (input.mouseLeftClicked) {
            for (int i = 0; i < static_cast<int>(currentCards_.size()); ++i) {
                float cx = 190.0f + i * 310.0f;
                RectF cardRect{cx, 225.0f, 280.0f, 300.0f};
                if (cardRect.contains(input.mousePos)) {
                    picked = i;
                    break;
                }
            }
        }
        if (picked >= 0 && picked < static_cast<int>(currentCards_.size())) {
            applyUpgrade(currentCards_[picked].id);
            audio_.play(SoundId::Upgrade);
            state_ = GameState::Playing;
            startWave(wave_ + 1);
        }
        break;
    }

    case GameState::Victory: {
        updateEffects(dt);
        RectF endlessBtn{460.0f, 435.0f, 360.0f, 54.0f};
        RectF newRunBtn{425.0f, 505.0f, 200.0f, 48.0f};
        RectF menuBtn{655.0f, 505.0f, 200.0f, 48.0f};
        if (input.confirmPressed || (input.mouseLeftClicked && endlessBtn.contains(input.mousePos))) {
            audio_.play(SoundId::Upgrade);
            endlessMode_ = true;
            rollUpgradeCards();
            state_ = GameState::UpgradeChoice;
        } else if (input.mouseLeftClicked && newRunBtn.contains(input.mousePos)) {
            audio_.play(SoundId::MenuClick);
            recordHighScore();
            startNewRun();
        } else if (input.mouseLeftClicked && menuBtn.contains(input.mousePos)) {
            audio_.play(SoundId::MenuClick);
            recordHighScore();
            state_ = GameState::Title;
        }
        break;
    }

    case GameState::GameOver: {
        updateEffects(dt);
        RectF retryBtn{440.0f, 505.0f, 190.0f, 52.0f};
        RectF menuBtn{650.0f, 505.0f, 190.0f, 52.0f};
        if (input.confirmPressed || (input.mouseLeftClicked && retryBtn.contains(input.mousePos))) {
            audio_.play(SoundId::MenuClick);
            startNewRun();
        } else if (input.mouseLeftClicked && menuBtn.contains(input.mousePos)) {
            audio_.play(SoundId::MenuClick);
            state_ = GameState::Title;
        }
        break;
    }
    }
}

void Game::updatePlaying(float dt, const InputState& input) {
    // Combo decay
    if (combo_ > 1) {
        comboTimer_ -= dt;
        if (comboTimer_ <= 0.0f) {
            combo_ = std::max(1, combo_ - 1);
            comboTimer_ = (combo_ > 1) ? 1.1f : 0.0f;
        }
    }

    if (waveBannerTimer_ > 0.0f) {
        waveBannerTimer_ -= dt;
    }

    // Player timers
    if (player_.invulnTimer > 0.0f) player_.invulnTimer -= dt;
    if (player_.hitFlash > 0.0f) player_.hitFlash -= dt;
    if (player_.fireCooldown > 0.0f) player_.fireCooldown -= dt;
    if (player_.dashCooldown > 0.0f) player_.dashCooldown -= dt;

    // Movement input
    Vec2 moveDir{};
    if (input.left) moveDir.x -= 1.0f;
    if (input.right) moveDir.x += 1.0f;
    if (input.up) moveDir.y -= 1.0f;
    if (input.down) moveDir.y += 1.0f;
    if (moveDir.lengthSq() > 0.0f) {
        moveDir = moveDir.normalized();
    }

    // Aiming
    Vec2 toMouse = input.mousePos - player_.pos;
    if (toMouse.lengthSq() > 1.0f) {
        player_.angle = angleOf(toMouse);
    }

    // Dash trigger
    if ((input.dashPressed || input.mouseRightClicked) &&
        player_.dashCooldown <= 0.0f && player_.dashTimer <= 0.0f) {
        player_.dashDir = (moveDir.lengthSq() > 0.0f) ? moveDir : Vec2::fromAngle(player_.angle);
        player_.dashTimer = 0.16f;
        player_.dashCooldown = player_.dashMaxCooldown;
        player_.invulnTimer = std::max(player_.invulnTimer, 0.22f);
        audio_.play(SoundId::Dash);
        spawnParticles(player_.pos, kCrimson, 14, 90.0f, 260.0f, 0.35f, 3.0f);

        if (player_.dashShockwave) {
            addShockwave(player_.pos, 130.0f, kCrimson, 0.28f, 3.0f);
            for (int i = static_cast<int>(enemies_.size()) - 1; i >= 0; --i) {
                float d = (enemies_[i].pos - player_.pos).length();
                if (d < 130.0f + enemies_[i].radius) {
                    enemies_[i].hp -= 2.5f;
                    enemies_[i].hitFlash = 0.12f;
                    if (enemies_[i].hp <= 0.0f) {
                        killEnemy(static_cast<size_t>(i), true);
                    }
                }
            }
        }
    }

    // Nova Pulse
    if (input.novaPressed && player_.novaCharge >= 100.0f) {
        triggerNova();
    }

    // Apply movement / dash physics
    if (player_.dashTimer > 0.0f) {
        player_.dashTimer -= dt;
        player_.vel = player_.dashDir * 940.0f;
        afterimages_.push_back({player_.pos, player_.angle, 0.22f, 0.22f, kCrimson});
    } else {
        const float maxSpeed = 335.0f;
        const float accel = 2200.0f;
        const float drag = 10.5f;
        if (moveDir.lengthSq() > 0.0f) {
            player_.vel += moveDir * accel * dt;
            if (player_.vel.length() > maxSpeed) {
                player_.vel = player_.vel.normalized() * maxSpeed;
            }
        } else {
            player_.vel *= std::exp(-drag * dt);
        }
    }

    player_.pos += player_.vel * dt;
    player_.pos.x = clampf(player_.pos.x, kArenaLeft + player_.radius, kArenaRight - player_.radius);
    player_.pos.y = clampf(player_.pos.y, kArenaTop + player_.radius, kArenaBottom - player_.radius);

    // Firing
    if ((input.fire || input.mouseLeftDown) && player_.fireCooldown <= 0.0f) {
        player_.fireCooldown = player_.fireInterval;
        Vec2 aimDir = Vec2::fromAngle(player_.angle);
        int streams = player_.bulletStreams;
        float spread = (streams > 1) ? 0.11f : 0.0f;
        for (int i = 0; i < streams; ++i) {
            float offsetIdx = static_cast<float>(i) - 0.5f * static_cast<float>(streams - 1);
            float shotAngle = player_.angle + offsetIdx * spread;
            Vec2 dir = Vec2::fromAngle(shotAngle);

            Bullet b{};
            b.pos = player_.pos + aimDir * 18.0f;
            b.vel = dir * player_.bulletSpeed;
            b.radius = 4.2f;
            b.damage = player_.bulletDamage;
            b.life = 1.6f;
            b.pierceLeft = player_.bulletPierce;
            b.fromPlayer = true;
            b.color = kCyan;
            bullets_.push_back(b);
        }
        audio_.play(SoundId::Shoot);
        spawnParticles(player_.pos + aimDir * 18.0f, kCyan, 2, 70.0f, 150.0f, 0.14f, 2.0f);
    }

    // Wave spawning
    if (enemiesToSpawn_ > 0) {
        spawnTimer_ -= dt;
        if (spawnTimer_ <= 0.0f) {
            float interval = clampf(1.18f - (wave_ - 1) * 0.045f, 0.34f, 1.18f);
            spawnTimer_ = interval;
            --enemiesToSpawn_;

            float roll = rng_.range(0.0f, 1.0f);
            EnemyType type = EnemyType::Drifter;
            if (wave_ >= 6 && roll > 0.86f) {
                type = EnemyType::Splitter;
            } else if (wave_ >= 4 && roll > 0.70f) {
                type = EnemyType::Spinner;
            } else if (wave_ >= 3 && roll > 0.52f) {
                type = EnemyType::PhaseWraith;
            } else if (wave_ >= 2 && roll > 0.34f) {
                type = EnemyType::PyreMaw;
            } else if (wave_ >= 2 && roll > 0.16f) {
                type = EnemyType::Dart;
            }
            spawnEnemy(type, randomEdgeSpawnPos());
        }
    } else if (enemies_.empty()) {
        if (waveClearDelay_ <= 0.0f) {
            waveClearDelay_ = 1.15f;
            audio_.play(SoundId::WaveClear);
            addFloatingText({640.0f, 240.0f}, L"WAVE CLEARED!", kGold, true);
        } else {
            waveClearDelay_ -= dt;
            if (waveClearDelay_ <= 0.0f) {
                if (!endlessMode_ && wave_ >= kFinalWave) {
                    newRecord_ = (score_ > 0 && (highScores_.empty() || score_ > highScores_.front().score));
                    audio_.play(SoundId::Upgrade);
                    state_ = GameState::Victory;
                } else if (wave_ % 2 == 0) {
                    rollUpgradeCards();
                    state_ = GameState::UpgradeChoice;
                } else {
                    startWave(wave_ + 1);
                }
            }
        }
    }

    updateEnemies(dt);
    updateBullets(dt);
    updateGems(dt);
    updateEffects(dt);
}

Vec2 Game::randomEdgeSpawnPos(float margin) {
    int edge = rng_.rangeInt(0, 3);
    switch (edge) {
    case 0: return {rng_.range(kArenaLeft + margin, kArenaRight - margin), kArenaTop + margin};
    case 1: return {rng_.range(kArenaLeft + margin, kArenaRight - margin), kArenaBottom - margin};
    case 2: return {kArenaLeft + margin, rng_.range(kArenaTop + margin, kArenaBottom - margin)};
    default: return {kArenaRight - margin, rng_.range(kArenaTop + margin, kArenaBottom - margin)};
    }
}

void Game::spawnEnemy(EnemyType type, Vec2 pos) {
    Enemy e{};
    e.type = type;
    e.pos = pos;
    e.phase = rng_.range(0.0f, kTwoPi);
    float hpScale = 1.0f + (wave_ - 1) * 0.085f;

    switch (type) {
    case EnemyType::Drifter:
        e.radius = 15.0f;
        e.hp = e.maxHp = std::max(2.0f, std::round(2.0f * hpScale));
        e.speed = 125.0f + std::min(75.0f, (wave_ - 1) * 3.5f);
        e.scoreValue = 100;
        e.spin = rng_.range(1.5f, 3.0f);
        break;
    case EnemyType::Dart:
        e.radius = 14.0f;
        e.hp = e.maxHp = std::max(2.0f, std::round(2.0f * hpScale));
        e.speed = 114.0f + std::min(40.0f, (wave_ - 1) * 2.5f);
        e.aiTimer = rng_.range(0.8f, 1.5f);
        e.scoreValue = 150;
        break;
    case EnemyType::Spinner:
        e.radius = 19.0f;
        e.hp = e.maxHp = std::max(3.0f, std::round(3.5f * hpScale));
        e.speed = 88.0f;
        e.aiCooldown = std::max(1.25f, 2.4f - (wave_ - 1) * 0.04f);
        e.aiTimer = rng_.range(0.8f, e.aiCooldown);
        e.scoreValue = 220;
        e.spin = 2.4f;
        break;
    case EnemyType::Splitter:
        e.radius = 23.0f;
        e.hp = e.maxHp = std::max(4.0f, std::round(4.5f * hpScale));
        e.speed = 90.0f;
        e.scoreValue = 250;
        e.spin = -1.6f;
        break;
    case EnemyType::MiniShard:
        e.radius = 10.5f;
        e.hp = e.maxHp = 1.0f;
        e.speed = 205.0f;
        e.scoreValue = 75;
        e.spin = 4.5f;
        break;
    case EnemyType::PyreMaw:
        e.radius = 20.0f;
        e.hp = e.maxHp = std::max(3.0f, std::round(3.5f * hpScale));
        e.speed = 98.0f;
        e.aiCooldown = 0.0f;
        e.aiTimer = rng_.range(1.0f, 1.7f);
        e.scoreValue = 240;
        break;
    case EnemyType::PhaseWraith:
        e.radius = 17.0f;
        e.hp = e.maxHp = std::max(3.0f, std::round(3.0f * hpScale));
        e.speed = 110.0f;
        e.aiTimer = rng_.range(1.4f, 2.1f);
        e.scoreValue = 230;
        e.spin = 2.6f;
        break;
    case EnemyType::Boss: {
        bool isFinalBoss = (!endlessMode_ && wave_ == kFinalWave);
        e.radius = isFinalBoss ? 48.0f : 42.0f;
        e.hp = e.maxHp = (36.0f + wave_ * 6.5f) * (isFinalBoss ? 1.25f : 1.0f);
        e.speed = isFinalBoss ? 82.0f : 74.0f;
        e.aiCooldown = isFinalBoss ? 1.25f : 1.55f;
        e.aiTimer = 1.1f;
        e.scoreValue = isFinalBoss ? 3500 : 1800;
        e.spin = 1.1f;
        break;
    }
    }

    enemies_.push_back(e);
    addShockwave(pos, e.radius * 2.2f, kMagenta.withAlpha(0.65f), 0.25f, 2.0f);
}

void Game::updateEnemies(float dt) {
    for (size_t i = 0; i < enemies_.size(); ++i) {
        Enemy& e = enemies_[i];
        if (e.hitFlash > 0.0f) e.hitFlash -= dt;

        Vec2 toPlayer = player_.pos - e.pos;
        float dist = toPlayer.length();
        Vec2 dir = (dist > 1e-4f) ? (toPlayer / dist) : Vec2{1.0f, 0.0f};

        switch (e.type) {
        case EnemyType::Drifter:
        case EnemyType::Splitter:
        case EnemyType::MiniShard: {
            e.angle += e.spin * dt;
            Vec2 perp{-dir.y, dir.x};
            float weave = std::sin(time_ * 3.0f + static_cast<float>(i)) * 0.28f;
            Vec2 move = (dir + perp * weave).normalized();
            e.vel = lerpVec(e.vel, move * e.speed, std::min(1.0f, dt * 6.0f));
            e.pos += e.vel * dt;
            break;
        }

        case EnemyType::Dart: {
            if (e.aiState == 0) {
                e.angle = angleOf(dir);
                e.vel = dir * e.speed;
                e.pos += e.vel * dt;
                e.aiTimer -= dt;
                if (e.aiTimer <= 0.0f && dist < 480.0f) {
                    e.aiState = 1;
                    e.aiTimer = 0.62f;
                    e.dashTarget = dir;
                    e.angle = angleOf(dir);
                }
            } else if (e.aiState == 1) {
                // Telegraphing
                e.vel *= std::exp(-12.0f * dt);
                e.pos += e.vel * dt;
                e.aiTimer -= dt;
                if (e.aiTimer <= 0.0f) {
                    e.aiState = 2;
                    e.aiTimer = 0.38f;
                    e.vel = e.dashTarget * 580.0f;
                }
            } else {
                // Lunging
                e.pos += e.vel * dt;
                e.aiTimer -= dt;
                if (e.aiTimer <= 0.0f) {
                    e.aiState = 0;
                    e.aiTimer = 1.15f;
                }
            }
            break;
        }

        case EnemyType::Spinner: {
            e.angle += e.spin * dt;
            Vec2 desiredVel{};
            Vec2 tangent{-dir.y, dir.x};
            if (dist > 290.0f) {
                desiredVel = (dir * 0.8f + tangent * 0.4f).normalized() * e.speed;
            } else if (dist < 190.0f) {
                desiredVel = (dir * -0.7f + tangent * 0.7f).normalized() * e.speed;
            } else {
                desiredVel = tangent * e.speed;
            }
            e.vel = lerpVec(e.vel, desiredVel, std::min(1.0f, dt * 4.5f));
            e.pos += e.vel * dt;

            e.aiTimer -= dt;
            if (e.aiTimer <= 0.0f) {
                e.aiTimer = e.aiCooldown;
                float baseAngle = angleOf(dir);
                for (int k = -1; k <= 1; ++k) {
                    Bullet b{};
                    float a = baseAngle + k * 0.22f;
                    b.pos = e.pos + Vec2::fromAngle(a) * (e.radius + 4.0f);
                    b.vel = Vec2::fromAngle(a) * 260.0f;
                    b.radius = 5.0f;
                    b.life = 3.2f;
                    b.fromPlayer = false;
                    b.color = kViolet;
                    bullets_.push_back(b);
                }
            }
            break;
        }

        case EnemyType::PyreMaw: {
            // Smoothly orient toward player
            float targetAngle = angleOf(dir);
            float diff = std::atan2(std::sin(targetAngle - e.angle), std::cos(targetAngle - e.angle));
            float turnSpeed = (e.aiState == 2) ? 1.8f : 4.2f;
            e.angle += clampf(diff, -turnSpeed * dt, turnSpeed * dt);

            if (e.aiState == 0) {
                // Stalking into flamethrower range
                Vec2 tangent{-dir.y, dir.x};
                Vec2 desired = (dist > 225.0f)
                                   ? (dir * 0.9f + tangent * 0.25f).normalized() * e.speed
                                   : (dist < 145.0f ? (dir * -0.5f + tangent * 0.7f).normalized() * e.speed
                                                    : tangent * (e.speed * 0.7f));
                e.vel = lerpVec(e.vel, desired, std::min(1.0f, dt * 5.0f));
                e.pos += e.vel * dt;
                e.aiTimer -= dt;
                if (e.aiTimer <= 0.0f && dist < 560.0f) {
                    e.aiState = 1; // Inhale / ignite telegraph
                    e.aiTimer = 0.45f;
                    e.angle = targetAngle;
                    addShockwave(e.pos + Vec2::fromAngle(e.angle) * e.radius, 52.0f, kOrange, 0.35f, 2.5f);
                }
            } else if (e.aiState == 1) {
                // Furnace charging
                e.vel *= std::exp(-8.0f * dt);
                e.pos += e.vel * dt;
                if (rng_.range(0.0f, 1.0f) < 28.0f * dt) {
                    Vec2 maw = e.pos + Vec2::fromAngle(e.angle) * (e.radius * 0.7f);
                    spawnParticles(maw, kGold, 1, 45.0f, 120.0f, 0.25f, 2.8f);
                }
                e.aiTimer -= dt;
                if (e.aiTimer <= 0.0f) {
                    e.aiState = 2; // Spew intense flame stream
                    e.aiTimer = 1.45f;
                    e.aiCooldown = 0.0f;
                    audio_.play(SoundId::Flame);
                    addScreenShake(3.2f);
                }
            } else {
                // Exhaling roaring cone of flames
                e.vel *= std::exp(-6.0f * dt);
                e.pos += e.vel * dt;
                e.aiTimer -= dt;
                e.aiCooldown -= dt;
                if (e.aiCooldown <= 0.0f) {
                    e.aiCooldown = 0.048f;
                    for (int p = 0; p < 3; ++p) {
                        float spread = (p == 0) ? rng_.range(-0.08f, 0.08f) : rng_.range(-0.26f, 0.26f);
                        float fa = e.angle + spread;
                        Vec2 fDir = Vec2::fromAngle(fa);
                        Bullet flame{};
                        flame.pos = e.pos + Vec2::fromAngle(e.angle) * (e.radius + 6.0f);
                        flame.vel = fDir * ((p == 0) ? rng_.range(470.0f, 570.0f) : rng_.range(380.0f, 490.0f));
                        flame.radius = rng_.range(8.0f, 12.0f);
                        flame.life = flame.maxLife = rng_.range(1.05f, 1.42f);
                        flame.fromPlayer = false;
                        flame.isFlame = true;
                        flame.color = kOrange;
                        bullets_.push_back(flame);
                    }
                }
                if (e.aiTimer <= 0.0f) {
                    e.aiState = 0;
                    e.aiTimer = rng_.range(1.3f, 1.9f);
                }
            }
            break;
        }

        case EnemyType::PhaseWraith: {
            e.angle += e.spin * dt;
            if (e.aiState == 0) {
                // Ethereal stalking glide
                Vec2 tangent{-dir.y, dir.x};
                Vec2 desired = (dir * 0.72f + tangent * 0.65f).normalized() * e.speed;
                e.vel = lerpVec(e.vel, desired, std::min(1.0f, dt * 5.0f));
                e.pos += e.vel * dt;
                e.aiTimer -= dt;
                if (e.aiTimer <= 0.0f) {
                    // Pick a flanking teleport destination around the player
                    float flankAngle = rng_.range(0.0f, kTwoPi);
                    float flankDist = rng_.range(155.0f, 245.0f);
                    Vec2 dest = player_.pos + Vec2::fromAngle(flankAngle) * flankDist;
                    dest.x = clampf(dest.x, kArenaLeft + 36.0f, kArenaRight - 36.0f);
                    dest.y = clampf(dest.y, kArenaTop + 36.0f, kArenaBottom - 36.0f);

                    e.dashTarget = dest;
                    e.aiState = 1; // Charging dimensional rift
                    e.aiTimer = 0.46f;
                    audio_.play(SoundId::Teleport);
                    addShockwave(e.pos, 48.0f, kViolet, 0.42f, 2.2f);
                    addShockwave(dest, 44.0f, kCyan, 0.44f, 2.0f);
                }
            } else if (e.aiState == 1) {
                // Folding space prior to snap-teleport
                e.vel *= std::exp(-10.0f * dt);
                e.pos += e.vel * dt;
                if (rng_.range(0.0f, 1.0f) < 26.0f * dt) {
                    spawnParticles(e.pos, kViolet, 1, 40.0f, 130.0f, 0.25f, 2.5f);
                    spawnParticles(e.dashTarget, kCyan, 1, 25.0f, 95.0f, 0.26f, 2.3f);
                }
                e.aiTimer -= dt;
                if (e.aiTimer <= 0.0f) {
                    // Departure burst
                    spawnParticles(e.pos, kViolet, 18, 80.0f, 260.0f, 0.42f, 3.0f);
                    addShockwave(e.pos, 64.0f, kViolet, 0.34f, 2.8f);

                    // Instantaneous spatial warp
                    e.pos = e.dashTarget;

                    // Arrival burst
                    spawnParticles(e.pos, kCyan, 24, 100.0f, 320.0f, 0.48f, 3.2f);
                    addShockwave(e.pos, 86.0f, kCyan, 0.38f, 3.2f);
                    addShockwave(e.pos, 52.0f, kWhite, 0.24f, 2.0f);

                    // Fire twin phase-bolts toward player upon materializing
                    Vec2 postDir = (player_.pos - e.pos).normalized();
                    float baseAim = angleOf(postDir);
                    for (int k : {-1, 1}) {
                        Bullet b{};
                        float a = baseAim + k * 0.16f;
                        b.pos = e.pos + Vec2::fromAngle(a) * (e.radius + 4.0f);
                        b.vel = Vec2::fromAngle(a) * 285.0f;
                        b.radius = 4.6f;
                        b.life = 2.8f;
                        b.fromPlayer = false;
                        b.color = kCyan;
                        bullets_.push_back(b);
                    }

                    e.aiState = 2; // Post-warp stabilize
                    e.aiTimer = 0.40f;
                }
            } else {
                e.vel *= std::exp(-8.0f * dt);
                e.pos += e.vel * dt;
                e.aiTimer -= dt;
                if (e.aiTimer <= 0.0f) {
                    e.aiState = 0;
                    e.aiTimer = rng_.range(1.6f, 2.3f);
                }
            }
            break;
        }

        case EnemyType::Boss: {
            e.angle += e.spin * dt;
            Vec2 tangent{-dir.y, dir.x};
            Vec2 move = (dist > 230.0f) ? (dir * 0.65f + tangent * 0.55f).normalized()
                                        : tangent;
            e.vel = lerpVec(e.vel, move * e.speed, std::min(1.0f, dt * 3.0f));
            e.pos += e.vel * dt;

            e.aiTimer -= dt;
            if (e.aiTimer <= 0.0f) {
                bool enraged = (e.hp < e.maxHp * 0.5f);
                e.aiTimer = enraged ? 0.85f : e.aiCooldown;
                e.aiState = (e.aiState + 1) % 3;

                if (e.aiState == 0 || e.aiState == 1) {
                    int count = enraged ? 12 : 8;
                    for (int k = 0; k < count; ++k) {
                        float a = e.angle + (kTwoPi * k) / static_cast<float>(count);
                        Bullet b{};
                        b.pos = e.pos + Vec2::fromAngle(a) * (e.radius + 6.0f);
                        b.vel = Vec2::fromAngle(a) * (enraged ? 280.0f : 235.0f);
                        b.radius = 5.8f;
                        b.life = 3.8f;
                        b.fromPlayer = false;
                        b.color = kCrimson;
                        bullets_.push_back(b);
                    }
                } else {
                    float aim = angleOf(dir);
                    for (int k = -2; k <= 2; ++k) {
                        float a = aim + k * 0.14f;
                        Bullet b{};
                        b.pos = e.pos + Vec2::fromAngle(a) * (e.radius + 6.0f);
                        b.vel = Vec2::fromAngle(a) * 340.0f;
                        b.radius = 6.2f;
                        b.life = 3.5f;
                        b.fromPlayer = false;
                        b.color = kGold;
                        bullets_.push_back(b);
                    }
                }
            }
            break;
        }
        }

        // Keep enemies inside arena bounds
        e.pos.x = clampf(e.pos.x, kArenaLeft + e.radius, kArenaRight - e.radius);
        e.pos.y = clampf(e.pos.y, kArenaTop + e.radius, kArenaBottom - e.radius);

        // Collision with player
        float hitDist = player_.radius + e.radius - 3.0f;
        if ((e.pos - player_.pos).lengthSq() < hitDist * hitDist) {
            damagePlayer(1);
            // Push enemy back slightly
            Vec2 push = (e.pos - player_.pos).normalized();
            e.pos += push * 26.0f;
        }
    }
}

void Game::updateBullets(float dt) {
    for (int i = static_cast<int>(bullets_.size()) - 1; i >= 0; --i) {
        Bullet& b = bullets_[i];
        if (b.isFlame) {
            b.vel *= std::exp(-0.55f * dt);
            b.radius += 12.0f * dt;
            if (rng_.range(0.0f, 1.0f) < 20.0f * dt) {
                Color sparkCol = (rng_.range(0.0f, 1.0f) > 0.45f) ? kGold : kCrimson;
                spawnParticles(b.pos, sparkCol, 1, 35.0f, 110.0f, 0.28f, 2.4f);
            }
        }
        b.pos += b.vel * dt;
        b.life -= dt;

        bool outOfBounds = (b.pos.x < kArenaLeft || b.pos.x > kArenaRight ||
                            b.pos.y < kArenaTop || b.pos.y > kArenaBottom);
        if (b.life <= 0.0f || outOfBounds) {
            if (outOfBounds) {
                spawnParticles(b.pos, b.color, 3, 40.0f, 110.0f, 0.18f, 2.0f);
            }
            bullets_.erase(bullets_.begin() + i);
            continue;
        }

        if (b.fromPlayer) {
            bool erased = false;
            for (int j = static_cast<int>(enemies_.size()) - 1; j >= 0; --j) {
                Enemy& e = enemies_[j];
                float r = b.radius + e.radius;
                if ((b.pos - e.pos).lengthSq() <= r * r) {
                    e.hp -= b.damage;
                    e.hitFlash = 0.09f;
                    spawnParticles(b.pos, b.color, 5, 70.0f, 190.0f, 0.22f, 2.4f);

                    if (e.hp <= 0.0f) {
                        killEnemy(static_cast<size_t>(j), true);
                    } else {
                        audio_.play(SoundId::Hit);
                    }

                    if (b.pierceLeft > 0) {
                        --b.pierceLeft;
                    } else {
                        bullets_.erase(bullets_.begin() + i);
                        erased = true;
                    }
                    break;
                }
            }
            if (erased) continue;
        } else {
            float r = b.radius + player_.radius - 2.0f;
            if ((b.pos - player_.pos).lengthSq() <= r * r) {
                spawnParticles(b.pos, b.color, 6, 80.0f, 200.0f, 0.25f, 2.5f);
                bullets_.erase(bullets_.begin() + i);
                damagePlayer(1);
            }
        }
    }
}

void Game::killEnemy(size_t index, bool allowSplit) {
    Enemy e = enemies_[index];
    enemies_.erase(enemies_.begin() + static_cast<ptrdiff_t>(index));

    Color c = kMagenta;
    switch (e.type) {
    case EnemyType::Drifter: c = kMagenta; break;
    case EnemyType::Dart: c = kOrange; break;
    case EnemyType::Spinner: c = kViolet; break;
    case EnemyType::Splitter: c = kLime; break;
    case EnemyType::MiniShard: c = kLime; break;
    case EnemyType::PyreMaw: c = kOrange; break;
    case EnemyType::PhaseWraith: c = kCyan; break;
    case EnemyType::Boss: c = kCrimson; break;
    }

    // Score & combo
    uint64_t gained = static_cast<uint64_t>(e.scoreValue) * static_cast<uint64_t>(combo_);
    score_ += gained;
    combo_ = std::min(16, combo_ + 1);
    comboTimer_ = kComboDuration;

    if (e.type == EnemyType::Boss) {
        audio_.play(SoundId::BigExplosion);
        addScreenShake(14.0f);
        hitStopTimer_ = 0.07f;
        spawnParticles(e.pos, kGold, 42, 120.0f, 420.0f, 0.75f, 4.5f);
        spawnParticles(e.pos, kCrimson, 36, 90.0f, 360.0f, 0.65f, 4.0f);
        addShockwave(e.pos, 220.0f, kGold, 0.5f, 4.5f);
        addFloatingText(e.pos, L"+" + formatScore(gained), kGold, true);
    } else {
        audio_.play(SoundId::Explosion);
        addScreenShake(4.2f);
        spawnParticles(e.pos, c, 16, 90.0f, 290.0f, 0.42f, 3.2f);
        addShockwave(e.pos, e.radius * 3.0f, c, 0.28f, 2.5f);
        addFloatingText(e.pos, L"+" + formatScore(gained), c, false);
    }

    // Drop gems
    int gemCount = (e.type == EnemyType::Boss) ? 14 : (e.type == EnemyType::MiniShard ? 1 : 2);
    for (int g = 0; g < gemCount; ++g) {
        Gem gem{};
        gem.pos = e.pos;
        gem.vel = rng_.unitCircle() * rng_.range(50.0f, 150.0f);
        gem.value = (e.type == EnemyType::Boss) ? 50 : 20;
        gem.novaAmount = (e.type == EnemyType::Boss) ? 6.0f : 5.5f;
        gems_.push_back(gem);
    }

    // Splitter spawns 2 mini shards
    if (allowSplit && e.type == EnemyType::Splitter) {
        for (int k = 0; k < 2; ++k) {
            Vec2 offset = rng_.unitCircle() * 16.0f;
            spawnEnemy(EnemyType::MiniShard, e.pos + offset);
        }
    }
}

void Game::damagePlayer(int amount) {
    if (player_.invulnTimer > 0.0f || state_ != GameState::Playing) {
        return;
    }

    player_.hp -= amount;
    player_.invulnTimer = 1.25f;
    player_.hitFlash = 0.25f;
    combo_ = 1;
    comboTimer_ = 0.0f;

    addScreenShake(11.0f);
    hitStopTimer_ = 0.055f;
    spawnParticles(player_.pos, kCrimson, 24, 110.0f, 340.0f, 0.5f, 3.6f);
    addShockwave(player_.pos, 140.0f, kCrimson, 0.35f, 3.5f);

    if (player_.hp <= 0) {
        player_.hp = 0;
        audio_.play(SoundId::GameOver);
        recordHighScore();
        state_ = GameState::GameOver;
    } else {
        audio_.play(SoundId::PlayerHurt);
        addFloatingText(player_.pos + Vec2{0.0f, -20.0f}, L"SHIELD HIT!", kCrimson, false);
    }
}

void Game::triggerNova() {
    player_.novaCharge = 0.0f;
    player_.invulnTimer = std::max(player_.invulnTimer, 0.65f);
    audio_.play(SoundId::Nova);
    addScreenShake(12.0f);
    hitStopTimer_ = 0.05f;
    addShockwave(player_.pos, 420.0f, kCyan, 0.5f, 5.0f);
    addShockwave(player_.pos, 300.0f, kGold, 0.4f, 3.0f);
    spawnParticles(player_.pos, kCyan, 36, 160.0f, 440.0f, 0.55f, 3.6f);
    addFloatingText(player_.pos + Vec2{0.0f, -28.0f}, L"NOVA PULSE!", kGold, true);

    // Clear enemy projectiles
    bullets_.erase(
        std::remove_if(bullets_.begin(), bullets_.end(),
                       [](const Bullet& b) { return !b.fromPlayer; }),
        bullets_.end());

    // Blast enemies within 400px
    for (int i = static_cast<int>(enemies_.size()) - 1; i >= 0; --i) {
        float d = (enemies_[i].pos - player_.pos).length();
        if (d <= 400.0f) {
            enemies_[i].hp -= 9.0f;
            enemies_[i].hitFlash = 0.16f;
            if (enemies_[i].hp <= 0.0f) {
                killEnemy(static_cast<size_t>(i), false);
            }
        }
    }
}

void Game::updateGems(float dt) {
    for (int i = static_cast<int>(gems_.size()) - 1; i >= 0; --i) {
        Gem& g = gems_[i];
        g.life -= dt;
        if (g.life <= 0.0f) {
            gems_.erase(gems_.begin() + i);
            continue;
        }

        Vec2 toPlayer = player_.pos - g.pos;
        float dist = toPlayer.length();
        if (dist < player_.pickupRadius && dist > 1e-3f) {
            Vec2 pull = (toPlayer / dist) * (460.0f + (player_.pickupRadius - dist) * 3.0f);
            g.vel = lerpVec(g.vel, pull, std::min(1.0f, dt * 12.0f));
        } else {
            g.vel *= std::exp(-5.0f * dt);
        }

        g.pos += g.vel * dt;
        g.pos.x = clampf(g.pos.x, kArenaLeft + 8.0f, kArenaRight - 8.0f);
        g.pos.y = clampf(g.pos.y, kArenaTop + 8.0f, kArenaBottom - 8.0f);

        if ((player_.pos - g.pos).length() <= player_.radius + 10.0f) {
            score_ += static_cast<uint64_t>(g.value * combo_);
            bool wasReady = player_.novaCharge >= 100.0f;
            player_.novaCharge = std::min(100.0f, player_.novaCharge + g.novaAmount * player_.novaGainMult);
            if (!wasReady && player_.novaCharge >= 100.0f) {
                addFloatingText(player_.pos + Vec2{0.0f, -26.0f}, L"NOVA READY [Q/E]", kGold, false);
            }
            audio_.play(SoundId::Pickup, combo_ - 1);
            gems_.erase(gems_.begin() + i);
        }
    }
}

void Game::updateEffects(float dt) {
    for (int i = static_cast<int>(particles_.size()) - 1; i >= 0; --i) {
        particles_[i].pos += particles_[i].vel * dt;
        particles_[i].vel *= std::exp(-4.5f * dt);
        particles_[i].life -= dt;
        if (particles_[i].life <= 0.0f) {
            particles_.erase(particles_.begin() + i);
        }
    }
    for (int i = static_cast<int>(shockwaves_.size()) - 1; i >= 0; --i) {
        shockwaves_[i].life -= dt;
        if (shockwaves_[i].life <= 0.0f) {
            shockwaves_.erase(shockwaves_.begin() + i);
        }
    }
    for (int i = static_cast<int>(afterimages_.size()) - 1; i >= 0; --i) {
        afterimages_[i].life -= dt;
        if (afterimages_[i].life <= 0.0f) {
            afterimages_.erase(afterimages_.begin() + i);
        }
    }
    for (int i = static_cast<int>(texts_.size()) - 1; i >= 0; --i) {
        texts_[i].pos += texts_[i].vel * dt;
        texts_[i].life -= dt;
        if (texts_[i].life <= 0.0f) {
            texts_.erase(texts_.begin() + i);
        }
    }
}

void Game::updateStars(float dt) {
    for (auto& s : stars_) {
        s.pos.y += s.speed * dt;
        if (s.pos.y > Renderer::kLogicalHeight) {
            s.pos.y = 0.0f;
            s.pos.x = rng_.range(0.0f, Renderer::kLogicalWidth);
        }
    }
}

void Game::spawnParticles(Vec2 pos, Color color, int count, float speedMin, float speedMax, float life, float size) {
    for (int i = 0; i < count; ++i) {
        Particle p{};
        p.pos = pos;
        p.vel = rng_.unitCircle() * rng_.range(speedMin, speedMax);
        p.life = p.maxLife = life * rng_.range(0.75f, 1.25f);
        p.size = size * rng_.range(0.7f, 1.3f);
        p.color = color;
        particles_.push_back(p);
    }
}

void Game::addShockwave(Vec2 pos, float maxRadius, Color color, float life, float thickness) {
    Shockwave s{};
    s.pos = pos;
    s.radius = 6.0f;
    s.maxRadius = maxRadius;
    s.life = s.maxLife = life;
    s.thickness = thickness;
    s.color = color;
    shockwaves_.push_back(s);
}

void Game::addFloatingText(Vec2 pos, const std::wstring& text, Color color, bool large) {
    FloatingText ft{};
    ft.pos = pos;
    ft.text = text;
    ft.color = color;
    ft.large = large;
    ft.life = ft.maxLife = large ? 1.4f : 0.85f;
    texts_.push_back(ft);
}

void Game::addScreenShake(float amount) {
    shakeIntensity_ = std::min(18.0f, std::max(shakeIntensity_, amount));
}

void Game::rollUpgradeCards() {
    std::vector<UpgradeCard> pool = {
        {UpgradeId::TwinCannons, L"MULTI-BARREL", L"+1 Projectile Stream\n(+10% Fire Interval)", kCyan},
        {UpgradeId::Overclock, L"OVERCLOCKED COIL", L"+22% Fire Rate\nFaster Sustained DPS", kGold},
        {UpgradeId::HyperVelocity, L"HYPER VELOCITY", L"+1 Projectile Pierce\n+20% Shot Speed", kViolet},
        {UpgradeId::PhaseCapacitors, L"PHASE CAPACITORS", L"-25% Dash Cooldown\nDash Emits Shockwave", kCyan},
        {UpgradeId::MagneticCore, L"MAGNETIC CORE", L"+65% Gem Magnet Range\n+15% Bullet Damage", kLime},
        {UpgradeId::HullPlating, L"AEGIS PLATING", L"+1 Max Shield\nRestore +2 Shields", kMagenta},
        {UpgradeId::NovaDynamo, L"NOVA DYNAMO", L"+40% Nova Charge Rate\nInstant +50% Nova", kOrange},
    };

    // Fisher-Yates shuffle
    for (int i = static_cast<int>(pool.size()) - 1; i > 0; --i) {
        int j = rng_.rangeInt(0, i);
        std::swap(pool[static_cast<size_t>(i)], pool[static_cast<size_t>(j)]);
    }

    currentCards_.assign(pool.begin(), pool.begin() + 3);
}

void Game::applyUpgrade(UpgradeId id) {
    switch (id) {
    case UpgradeId::TwinCannons:
        player_.bulletStreams = std::min(5, player_.bulletStreams + 1);
        player_.fireInterval *= 1.10f;
        break;
    case UpgradeId::Overclock:
        player_.fireInterval = std::max(0.055f, player_.fireInterval * 0.78f);
        break;
    case UpgradeId::HyperVelocity:
        player_.bulletPierce += 1;
        player_.bulletSpeed *= 1.20f;
        break;
    case UpgradeId::PhaseCapacitors:
        player_.dashMaxCooldown = std::max(0.55f, player_.dashMaxCooldown * 0.75f);
        player_.dashShockwave = true;
        break;
    case UpgradeId::MagneticCore:
        player_.pickupRadius *= 1.65f;
        player_.bulletDamage *= 1.15f;
        break;
    case UpgradeId::HullPlating:
        player_.maxHp += 1;
        player_.hp = std::min(player_.maxHp, player_.hp + 2);
        break;
    case UpgradeId::NovaDynamo:
        player_.novaGainMult *= 1.40f;
        player_.novaCharge = std::min(100.0f, player_.novaCharge + 50.0f);
        break;
    }
}

void Game::loadHighScores() {
    highScores_.clear();
    std::ifstream in{std::filesystem::path(highScorePath_)};
    if (!in.is_open()) return;

    uint64_t sc = 0;
    int wv = 1;
    while (in >> sc >> wv) {
        highScores_.push_back({sc, wv});
    }
    std::sort(highScores_.begin(), highScores_.end(),
              [](const HighScoreEntry& a, const HighScoreEntry& b) {
                  return a.score > b.score;
              });
    if (highScores_.size() > 5) {
        highScores_.resize(5);
    }
}

void Game::saveHighScores() {
    std::ofstream out{std::filesystem::path(highScorePath_), std::ios::trunc};
    if (!out.is_open()) return;
    for (const auto& entry : highScores_) {
        out << entry.score << " " << entry.wave << "\n";
    }
}

void Game::recordHighScore() {
    if (score_ == 0) return;
    if (highScores_.empty() || score_ > highScores_.front().score) {
        newRecord_ = true;
    }
    highScores_.push_back({score_, wave_});
    std::sort(highScores_.begin(), highScores_.end(),
              [](const HighScoreEntry& a, const HighScoreEntry& b) {
                  return a.score > b.score;
              });
    if (highScores_.size() > 5) {
        highScores_.resize(5);
    }
    saveHighScores();
}

void Game::render() {
    if (!renderer_.beginFrame(kBgColor, shakeOffset_)) {
        return;
    }

    renderArenaBackground();

    if (state_ == GameState::Title) {
        renderTitleScreen();
    } else {
        renderEntities();
        renderer_.resetTransform();
        renderHud();

        if (state_ == GameState::Paused) {
            renderPauseOverlay();
        } else if (state_ == GameState::UpgradeChoice) {
            renderUpgradeOverlay();
        } else if (state_ == GameState::Victory) {
            renderVictoryOverlay();
        } else if (state_ == GameState::GameOver) {
            renderGameOverOverlay();
        }
    }

    renderCrosshair(lastMousePos_);
    renderer_.endFrame();
}

void Game::renderArenaBackground() {
    // Twinkling starfield
    for (const auto& s : stars_) {
        float pulse = 0.7f + 0.3f * std::sin(time_ * 2.5f + s.phase);
        renderer_.fillCircle(s.pos, s.size, kWhite.withAlpha(s.alpha * pulse));
    }

    // Subtle tactical grid inside arena
    Color gridCol{0.12f, 0.24f, 0.42f, 0.22f};
    const float step = 64.0f;
    for (float x = kArenaLeft + step; x < kArenaRight; x += step) {
        renderer_.drawLine({x, kArenaTop}, {x, kArenaBottom}, gridCol, 1.0f);
    }
    for (float y = kArenaTop + step; y < kArenaBottom; y += step) {
        renderer_.drawLine({kArenaLeft, y}, {kArenaRight, y}, gridCol, 1.0f);
    }

    // Glowing arena perimeter
    renderer_.drawRect(kArenaLeft, kArenaTop, kArenaRight - kArenaLeft, kArenaBottom - kArenaTop,
                       kCyan.withAlpha(0.18f), 6.0f);
    renderer_.drawRect(kArenaLeft, kArenaTop, kArenaRight - kArenaLeft, kArenaBottom - kArenaTop,
                       kCyan.withAlpha(0.65f), 2.0f);
}

void Game::renderEntities() {
    // Shockwaves
    for (const auto& sw : shockwaves_) {
        float t = 1.0f - (sw.life / sw.maxLife);
        float r = lerpf(6.0f, sw.maxRadius, 1.0f - (1.0f - t) * (1.0f - t));
        float alpha = (1.0f - t);
        renderer_.drawGlowCircle(sw.pos, r, sw.color.withAlpha(alpha * 0.85f), sw.thickness * (1.0f - t * 0.5f));
    }

    // Gems
    for (const auto& g : gems_) {
        float pulse = 0.85f + 0.15f * std::sin(time_ * 9.0f + g.pos.x);
        float alpha = std::min(1.0f, g.life);
        renderer_.drawRegularPolygon(g.pos, 5.5f * pulse, 4, time_ * 3.0f,
                                     kLime.withAlpha(alpha), 1.8f, kLime.withAlpha(0.35f * alpha), true);
    }

    // Afterimages
    for (const auto& ai : afterimages_) {
        float alpha = (ai.life / ai.maxLife) * 0.45f;
        renderSpaceship(ai.pos, ai.angle, 1.0f, ai.color, ai.color.withAlpha(0.22f), false, alpha);
    }

    // Particles
    for (const auto& p : particles_) {
        float alpha = clampf(p.life / p.maxLife, 0.0f, 1.0f);
        renderer_.fillCircle(p.pos, p.size * (0.4f + 0.6f * alpha), p.color.withAlpha(alpha));
    }

    // Enemies (Unfathomable Aliens)
    for (const auto& e : enemies_) {
        renderAlien(e);
    }

    // Bullets & Flame Plumes
    for (const auto& b : bullets_) {
        if (b.isFlame) {
            float lifeFrac = clampf(b.life / std::max(0.01f, b.maxLife), 0.0f, 1.0f);
            float flicker = 0.86f + 0.28f * std::sin(time_ * 42.0f + b.pos.x * 0.17f + b.pos.y * 0.13f);
            float r = b.radius * flicker;
            Vec2 dir = (b.vel.lengthSq() > 1.0f) ? b.vel.normalized() : Vec2{1.0f, 0.0f};
            Vec2 side{-dir.y, dir.x};
            float wobble = std::sin(time_ * 36.0f + b.pos.x * 0.25f) * (r * 0.32f);

            Color outer = lerpColor(kCrimson, kOrange, lifeFrac);
            Color mid = lerpColor(kOrange, kGold, lifeFrac);

            // Outer blazing heat aura
            renderer_.fillCircle(b.pos - dir * (r * 0.35f), r * 1.65f, outer.withAlpha(0.24f * lifeFrac));

            // Swept roaring flame tongue silhouette
            std::vector<Vec2> tongue = {
                b.pos + dir * (r * 1.35f),
                b.pos + dir * (r * 0.35f) + side * (r * 0.92f),
                b.pos - dir * (r * 1.15f) + side * (r * 0.55f + wobble),
                b.pos - dir * (r * 2.15f) + side * (wobble * 1.4f),
                b.pos - dir * (r * 1.15f) - side * (r * 0.55f - wobble),
                b.pos + dir * (r * 0.35f) - side * (r * 0.92f),
            };
            renderer_.drawClosedBlob(tongue, outer.withAlpha(0.90f * lifeFrac), 2.0f,
                                     mid.withAlpha(0.72f * lifeFrac), true);

            // Incandescent white-gold core
            renderer_.fillCircle(b.pos + dir * (r * 0.15f), r * 0.56f, kGold.withAlpha(0.88f * lifeFrac));
            renderer_.fillCircle(b.pos + dir * (r * 0.25f), r * 0.30f, kWhite.withAlpha(0.92f * lifeFrac));
        } else {
            renderer_.fillCircle(b.pos, b.radius * 1.7f, b.color.withAlpha(0.24f));
            renderer_.fillCircle(b.pos, b.radius, kWhite);
            renderer_.drawCircle(b.pos, b.radius, b.color, 1.5f);
        }
    }

    // Player Ship (Red Interceptor Spaceship)
    bool blinkHide = (player_.invulnTimer > 0.0f) && (static_cast<int>(time_ * 20.0f) % 2 == 0);
    if (!blinkHide) {
        float speedRatio = clampf(player_.vel.length() / 335.0f, 0.0f, 2.2f);
        Color hullStroke = (player_.hitFlash > 0.0f) ? kWhite : Color{1.0f, 0.16f, 0.22f, 1.0f};
        Color hullFill = (player_.hitFlash > 0.0f) ? Color{1.0f, 0.45f, 0.45f, 0.85f}
                                                  : Color{0.38f, 0.04f, 0.08f, 0.90f};
        renderSpaceship(player_.pos, player_.angle, speedRatio, hullStroke, hullFill, true, 1.0f);
    }

    // Floating Texts
    for (const auto& ft : texts_) {
        float alpha = clampf(ft.life / ft.maxLife, 0.0f, 1.0f);
        renderer_.drawText(ft.text, ft.pos.x - 180.0f, ft.pos.y - 22.0f, 360.0f, 44.0f,
                           ft.color.withAlpha(alpha),
                           ft.large ? FontStyle::Heading : FontStyle::HudSmall,
                           TextAlign::Center);
    }
}

void Game::renderSpaceship(Vec2 pos, float angle, float speedRatio, Color hullStroke,
                           Color hullFill, bool fullDetail, float alpha) {
    const Vec2 fwd = Vec2::fromAngle(angle);
    const Vec2 right{-fwd.y, fwd.x};
    auto toWorld = [&](float f, float r) { return pos + fwd * f + right * r; };

    // Twin engine exhaust plumes behind the nacelles
    if (fullDetail) {
        float flicker = 0.85f + 0.30f * std::sin(time_ * 48.0f);
        float flameLen = (7.5f + speedRatio * 9.5f) * flicker;
        for (int s : {-1, 1}) {
            float sf = static_cast<float>(s);
            Vec2 nozzle = toWorld(-12.5f, sf * 5.8f);
            std::vector<Vec2> outerFlame = {
                nozzle + right * (sf * 2.6f),
                toWorld(-12.5f - flameLen, sf * 5.8f),
                nozzle - right * (sf * 2.6f),
            };
            renderer_.drawPolygon(outerFlame, Color{1.0f, 0.45f, 0.12f, 0.9f}, 1.2f,
                                  Color{1.0f, 0.38f, 0.08f, 0.65f}, true);

            std::vector<Vec2> coreFlame = {
                nozzle + right * (sf * 1.4f),
                toWorld(-12.5f - flameLen * 0.58f, sf * 5.8f),
                nozzle - right * (sf * 1.4f),
            };
            renderer_.drawPolygon(coreFlame, kGold.withAlpha(0.95f), 0.8f, kWhite.withAlpha(0.9f), false);
        }

        // Wing-mounted laser cannon barrels
        for (int s : {-1, 1}) {
            float sf = static_cast<float>(s);
            renderer_.drawLine(toWorld(3.0f, sf * 10.5f), toWorld(12.5f, sf * 10.5f),
                               Color{1.0f, 0.65f, 0.25f, 0.95f}, 2.0f);
        }
    }

    // Swept-wing red starfighter hull
    std::vector<Vec2> hull = {
        toWorld(22.0f, 0.0f),    // Needle nose
        toWorld(9.0f, 5.2f),     // Forward intake shoulder
        toWorld(4.0f, 9.5f),     // Inner wing root
        toWorld(-5.5f, 19.5f),   // Swept wingtip front
        toWorld(-13.5f, 18.0f),  // Wingtip fin back
        toWorld(-9.5f, 9.2f),    // Nacelle outer
        toWorld(-13.0f, 8.2f),   // Right engine nozzle outer
        toWorld(-13.0f, 3.4f),   // Right engine nozzle inner
        toWorld(-9.0f, 0.0f),    // Center tail recess
        toWorld(-13.0f, -3.4f),  // Left engine nozzle inner
        toWorld(-13.0f, -8.2f),  // Left engine nozzle outer
        toWorld(-9.5f, -9.2f),   // Nacelle outer
        toWorld(-13.5f, -18.0f), // Wingtip fin back
        toWorld(-5.5f, -19.5f),  // Swept wingtip front
        toWorld(4.0f, -9.5f),    // Inner wing root
        toWorld(9.0f, -5.2f),    // Forward intake shoulder
    };
    renderer_.drawPolygon(hull, hullStroke.withAlpha(alpha), fullDetail ? 2.1f : 1.5f,
                          hullFill.withAlpha(hullFill.a * alpha), fullDetail);

    if (fullDetail) {
        // Wing racing stripes / crimson-gold trim
        for (int s : {-1, 1}) {
            float sf = static_cast<float>(s);
            renderer_.drawLine(toWorld(1.0f, sf * 7.5f), toWorld(-8.5f, sf * 15.5f),
                               kGold.withAlpha(0.75f), 1.4f);
        }

        // Armored dorsal spine
        renderer_.drawLine(toWorld(16.0f, 0.0f), toWorld(-7.0f, 0.0f),
                           Color{1.0f, 0.48f, 0.45f, 0.7f}, 1.5f);

        // Glowing cyan-tinted cockpit canopy
        std::vector<Vec2> canopy = {
            toWorld(11.0f, 0.0f),
            toWorld(3.5f, 3.3f),
            toWorld(-3.5f, 2.4f),
            toWorld(-3.5f, -2.4f),
            toWorld(3.5f, -3.3f),
        };
        renderer_.drawClosedBlob(canopy, kCyan.withAlpha(0.95f), 1.4f,
                                 Color{0.12f, 0.72f, 0.95f, 0.85f}, true);
        renderer_.fillCircle(toWorld(4.2f, -0.8f), 1.6f, kWhite.withAlpha(0.85f));
    }
}

void Game::renderAlien(const Enemy& e) {
    const float t = time_ + e.phase;
    const Vec2 toPlayer = player_.pos - e.pos;
    const float lookAngle = (toPlayer.lengthSq() > 1.0f) ? angleOf(toPlayer) : e.angle;
    const bool flashing = (e.hitFlash > 0.0f);

    auto drawTentacle = [&](Vec2 root, float baseAngle, float len, float waveFreq,
                            float waveAmp, Color col, float thickness, bool tipBulb) {
        Vec2 dir = Vec2::fromAngle(baseAngle);
        Vec2 perp{-dir.y, dir.x};
        float s1 = std::sin(t * waveFreq) * waveAmp;
        float s2 = std::cos(t * waveFreq * 1.35f + 1.1f) * waveAmp * 1.25f;
        Vec2 c1 = root + dir * (len * 0.36f) + perp * s1;
        Vec2 c2 = root + dir * (len * 0.72f) - perp * s2;
        Vec2 tip = root + dir * len + perp * (s1 * 0.55f + s2 * 0.45f);
        renderer_.drawBezier(root, c1, c2, tip, col, thickness, true);
        if (tipBulb) {
            renderer_.fillCircle(tip, thickness * 1.15f, kWhite.withAlpha(0.85f));
            renderer_.drawCircle(tip, thickness * 1.6f, col.withAlpha(0.7f), 1.0f);
        }
    };

    switch (e.type) {
    case EnemyType::Drifter: {
        // Void Jelly / Whisperer: undulating siphonophore bell + trailing tentacles + 3 asymmetrical eyes
        Color rim = flashing ? kWhite : kMagenta;
        Color fill = flashing ? Color{1.0f, 1.0f, 1.0f, 0.35f} : Color{0.18f, 0.04f, 0.24f, 0.72f};

        float moveAngle = (e.vel.lengthSq() > 16.0f) ? angleOf(e.vel) : lookAngle;
        float tailBase = moveAngle + kPi;
        for (int k = -2; k <= 2; ++k) {
            float ta = tailBase + k * 0.30f;
            Vec2 root = e.pos + Vec2::fromAngle(ta) * (e.radius * 0.68f);
            float len = e.radius * (1.25f - std::abs(k) * 0.14f);
            drawTentacle(root, ta + std::sin(t * 2.2f + k) * 0.18f, len,
                         4.2f + k * 0.4f, 6.5f, rim.withAlpha(0.82f), 1.6f, (k % 2 == 0));
        }

        std::vector<Vec2> bell;
        constexpr int kPts = 14;
        bell.reserve(kPts);
        for (int i = 0; i < kPts; ++i) {
            float a = e.angle * 0.35f + (kTwoPi * i) / kPts;
            float ripple = 1.0f + 0.16f * std::sin(3.0f * a + t * 3.4f) +
                           0.10f * std::cos(5.0f * a - t * 2.1f);
            bell.push_back(e.pos + Vec2::fromAngle(a) * (e.radius * ripple));
        }
        renderer_.drawClosedBlob(bell, rim, 2.0f, fill, true);

        // Cluster of 3 asymmetrical gazing eyes
        renderer_.drawAlienEye(e.pos + Vec2::fromAngle(lookAngle + 0.35f) * 5.2f, 4.3f,
                               lookAngle, 0.22f, rim, kCyan, Color{0.02f, 0.0f, 0.05f, 1.0f});
        renderer_.drawAlienEye(e.pos + Vec2::fromAngle(lookAngle - 0.65f) * 5.8f, 3.3f,
                               lookAngle, 0.20f, rim, kGold, Color{0.02f, 0.0f, 0.05f, 1.0f});
        renderer_.drawAlienEye(e.pos + Vec2::fromAngle(lookAngle + 2.3f) * 4.5f, 2.6f,
                               lookAngle, 0.24f, rim, kMagenta, Color{0.02f, 0.0f, 0.05f, 1.0f});
        break;
    }

    case EnemyType::Dart: {
        // Rift Stalker / Razor Maw: hunched bio-scythe + snapping chitin mandibles + whip tail
        Color rim = flashing ? kWhite : kOrange;
        Color fill = flashing ? Color{1.0f, 1.0f, 1.0f, 0.4f} : Color{0.24f, 0.07f, 0.03f, 0.78f};
        Vec2 fwd = Vec2::fromAngle(e.angle);
        Vec2 right{-fwd.y, fwd.x};

        // Psychic telegraph lock-on beam when preparing to lunge
        if (e.aiState == 1) {
            Vec2 endPt = e.pos + e.dashTarget * 380.0f;
            float pulse = 0.55f + 0.45f * std::sin(t * 28.0f);
            renderer_.drawLine(e.pos, endPt, kCrimson.withAlpha(pulse), 2.2f);
            renderer_.drawLine(e.pos, endPt, kGold.withAlpha(pulse * 0.45f), 0.9f);
        }

        // Twin trailing whip-flagella
        drawTentacle(e.pos - fwd * (e.radius * 0.8f) + right * 4.0f, e.angle + kPi + 0.22f,
                     e.radius * 1.55f, 7.5f, 5.5f, rim.withAlpha(0.8f), 1.4f, false);
        drawTentacle(e.pos - fwd * (e.radius * 0.8f) - right * 4.0f, e.angle + kPi - 0.22f,
                     e.radius * 1.55f, 7.5f, -5.5f, rim.withAlpha(0.8f), 1.4f, false);

        // Organic carapace
        float breathe = std::sin(t * 6.0f) * 1.4f;
        std::vector<Vec2> body = {
            e.pos + fwd * (e.radius * 1.15f),
            e.pos + fwd * 4.0f + right * (e.radius * 0.82f + breathe),
            e.pos - fwd * (e.radius * 0.85f) + right * (e.radius * 0.48f),
            e.pos - fwd * (e.radius * 1.15f),
            e.pos - fwd * (e.radius * 0.85f) - right * (e.radius * 0.48f),
            e.pos + fwd * 4.0f - right * (e.radius * 0.82f + breathe),
        };
        renderer_.drawClosedBlob(body, rim, 2.0f, fill, true);

        // Twin curved mandibles (flare open wide during telegraph!)
        float jawOpen = (e.aiState == 1) ? 0.85f : (0.28f + 0.14f * std::sin(t * 8.0f));
        for (int s : {-1, 1}) {
            float sf = static_cast<float>(s);
            Vec2 jawRoot = e.pos + fwd * (e.radius * 0.6f) + right * (sf * 6.5f);
            Vec2 jawC1 = jawRoot + fwd * 9.0f + right * (sf * (7.0f + jawOpen * 10.0f));
            Vec2 jawC2 = jawRoot + fwd * 16.0f + right * (sf * (4.0f + jawOpen * 6.0f));
            Vec2 jawTip = jawRoot + fwd * 18.0f + right * (sf * (jawOpen * 2.5f - 2.0f));
            renderer_.drawBezier(jawRoot, jawC1, jawC2, jawTip,
                                 e.aiState == 1 ? kCrimson : rim, 2.2f, true);
        }

        // Single burning predator eye
        renderer_.drawAlienEye(e.pos + fwd * 2.5f, 5.2f, lookAngle,
                               e.aiState == 1 ? 0.12f : 0.24f,
                               rim, e.aiState == 1 ? kCrimson : kGold, kWhite);
        break;
    }

    case EnemyType::Spinner: {
        // Ophanim / Astral Halo: weeping outer tendrils, counter-rotating broken halo + 4 satellite eyes + central eye
        Color rim = flashing ? kWhite : kViolet;
        Color fill = flashing ? Color{1.0f, 1.0f, 1.0f, 0.35f} : Color{0.14f, 0.04f, 0.28f, 0.78f};

        // 4 outer weeping tendrils
        for (int k = 0; k < 4; ++k) {
            float a = e.angle + (kTwoPi * k) / 4.0f;
            Vec2 root = e.pos + Vec2::fromAngle(a) * (e.radius * 0.85f);
            drawTentacle(root, a + 0.45f, e.radius * 1.15f, 3.8f, 6.0f,
                         rim.withAlpha(0.75f), 1.5f, true);
        }

        // 3 counter-rotating eldritch crescent arcs & orbiting eyeballs
        for (int k = 0; k < 3; ++k) {
            float a0 = -e.angle * 1.35f + (kTwoPi * k) / 3.0f;
            float a1 = a0 + 1.35f;
            float rRing = e.radius * 1.12f;
            Vec2 p0 = e.pos + Vec2::fromAngle(a0) * rRing;
            Vec2 p1 = e.pos + Vec2::fromAngle(a1) * rRing;
            Vec2 mid = Vec2::fromAngle((a0 + a1) * 0.5f) * (rRing * 1.28f);
            renderer_.drawBezier(p0, e.pos + mid * 0.9f, e.pos + mid * 0.9f, p1,
                                 kGold.withAlpha(0.75f), 1.6f, true);
            renderer_.drawAlienEye(p0, 3.4f, lookAngle, 0.20f, rim, kGold,
                                   Color{0.02f, 0.0f, 0.06f, 1.0f});
        }

        // Undulating fleshy inner ring
        std::vector<Vec2> core;
        constexpr int kPts = 12;
        core.reserve(kPts);
        for (int i = 0; i < kPts; ++i) {
            float a = e.angle + (kTwoPi * i) / kPts;
            float r = e.radius * (0.78f + 0.14f * std::sin(4.0f * a - t * 4.0f));
            core.push_back(e.pos + Vec2::fromAngle(a) * r);
        }
        renderer_.drawClosedBlob(core, rim, 2.0f, fill, true);

        // Giant all-seeing central eye
        renderer_.drawAlienEye(e.pos, e.radius * 0.48f, lookAngle, 0.22f,
                               rim, kMagenta, Color{0.02f, 0.0f, 0.06f, 1.0f});
        break;
    }

    case EnemyType::Splitter: {
        // Brood Cyst / Chimera Hive: swollen pulsating parasitic sac with squirming embryos inside
        Color rim = flashing ? kWhite : kLime;
        Color fill = flashing ? Color{1.0f, 1.0f, 1.0f, 0.35f} : Color{0.05f, 0.20f, 0.10f, 0.72f};

        // Short twitching cilia around the membrane
        for (int k = 0; k < 6; ++k) {
            float a = e.angle + (kTwoPi * k) / 6.0f;
            Vec2 root = e.pos + Vec2::fromAngle(a) * (e.radius * 0.92f);
            drawTentacle(root, a, e.radius * 0.65f, 6.0f + k * 0.5f, 4.5f,
                         rim.withAlpha(0.7f), 1.4f, false);
        }

        std::vector<Vec2> sac;
        constexpr int kPts = 16;
        sac.reserve(kPts);
        for (int i = 0; i < kPts; ++i) {
            float a = e.angle * 0.4f + (kTwoPi * i) / kPts;
            float lobe = 1.0f + 0.18f * std::sin(3.0f * a + t * 2.8f) +
                         0.09f * std::cos(6.0f * a - t * 3.5f);
            sac.push_back(e.pos + Vec2::fromAngle(a) * (e.radius * lobe));
        }
        renderer_.drawClosedBlob(sac, rim, 2.2f, fill, true);

        // Two visible embryonic nuclei squirming inside the translucent sac
        for (int k = 0; k < 2; ++k) {
            float ea = t * 1.9f + k * kPi;
            Vec2 ePos = e.pos + Vec2::fromAngle(ea) * (e.radius * 0.38f);
            renderer_.fillCircle(ePos, 5.2f, kLime.withAlpha(0.28f));
            renderer_.drawAlienEye(ePos, 4.2f, lookAngle + k * 0.4f, 0.28f,
                                   rim, kGold, Color{0.01f, 0.05f, 0.02f, 1.0f});
        }
        break;
    }

    case EnemyType::MiniShard: {
        // Void Larva: frantic skittering parasite with 4 curved legs + glowing dorsal eye
        Color rim = flashing ? kWhite : kLime;
        Color fill = flashing ? Color{1.0f, 1.0f, 1.0f, 0.4f} : Color{0.06f, 0.22f, 0.08f, 0.8f};
        float moveAngle = (e.vel.lengthSq() > 4.0f) ? angleOf(e.vel) : lookAngle;
        Vec2 fwd = Vec2::fromAngle(moveAngle);
        Vec2 right{-fwd.y, fwd.x};

        // 4 skittering legs
        for (int side : {-1, 1}) {
            float sf = static_cast<float>(side);
            for (int leg = 0; leg < 2; ++leg) {
                float swing = std::sin(t * 16.0f + leg * 1.8f + sf) * 4.5f;
                Vec2 root = e.pos + fwd * (2.0f - leg * 5.0f) + right * (sf * 4.0f);
                Vec2 knee = root + right * (sf * 7.5f) + fwd * (swing + 2.0f);
                Vec2 foot = root + right * (sf * 11.5f) - fwd * (4.0f - swing * 0.5f);
                renderer_.drawBezier(root, knee, knee, foot, rim.withAlpha(0.85f), 1.4f, false);
            }
        }

        std::vector<Vec2> larva = {
            e.pos + fwd * (e.radius * 1.15f),
            e.pos + right * (e.radius * 0.72f),
            e.pos - fwd * (e.radius * 1.05f),
            e.pos - right * (e.radius * 0.72f),
        };
        renderer_.drawClosedBlob(larva, rim, 1.8f, fill, true);
        renderer_.drawAlienEye(e.pos + fwd * 2.5f, 3.2f, lookAngle, 0.22f,
                               rim, kGold, Color{0.02f, 0.05f, 0.02f, 1.0f});
        break;
    }

    case EnemyType::PyreMaw: {
        // Pyre Maw: furnace-bellied eldritch horror with twin ember horns, magma veins,
        // and a gaping thermal gullet that spews streams of fire
        const bool charging = (e.aiState == 1);
        const bool breathing = (e.aiState == 2);
        Color rim = flashing ? kWhite : (breathing ? kGold : kOrange);
        Color fill = flashing ? Color{1.0f, 1.0f, 1.0f, 0.35f} : Color{0.26f, 0.05f, 0.02f, 0.84f};
        Vec2 fwd = Vec2::fromAngle(e.angle);
        Vec2 right{-fwd.y, fwd.x};

        // Trailing heat-cilia
        for (int k = -1; k <= 1; ++k) {
            float ta = e.angle + kPi + k * 0.42f;
            Vec2 root = e.pos + Vec2::fromAngle(ta) * (e.radius * 0.78f);
            drawTentacle(root, ta, e.radius * 1.05f, 5.5f + k, 5.0f,
                         kCrimson.withAlpha(0.8f), 1.6f, true);
        }

        // Swollen furnace-thorax
        float swell = charging ? (1.0f + 0.14f * std::sin(t * 24.0f)) : 1.0f;
        std::vector<Vec2> body;
        constexpr int kPts = 14;
        body.reserve(kPts);
        for (int i = 0; i < kPts; ++i) {
            float a = e.angle + (kTwoPi * i) / kPts;
            float r = e.radius * swell * (0.94f + 0.14f * std::sin(3.0f * a + t * 4.2f));
            body.push_back(e.pos + Vec2::fromAngle(a) * r);
        }
        renderer_.drawClosedBlob(body, rim, 2.2f, fill, true);

        // Glowing internal magma ribs
        for (int s : {-1, 1}) {
            float sf = static_cast<float>(s);
            Vec2 p0 = e.pos - fwd * (e.radius * 0.55f) + right * (sf * 4.0f);
            Vec2 c1 = e.pos + right * (sf * e.radius * 0.75f);
            Vec2 p1 = e.pos + fwd * (e.radius * 0.68f) + right * (sf * 6.0f);
            renderer_.drawBezier(p0, c1, c1, p1, kGold.withAlpha(breathing ? 0.95f : 0.55f), 1.5f, false);

            // Twin hooked ember-horns framing the maw
            Vec2 hRoot = e.pos + fwd * (e.radius * 0.45f) + right * (sf * 10.0f);
            Vec2 hC1 = hRoot + fwd * 11.0f + right * (sf * 8.0f);
            Vec2 hTip = hRoot + fwd * 18.0f + right * (sf * (breathing ? 5.0f : 2.0f));
            renderer_.drawBezier(hRoot, hC1, hC1, hTip, kCrimson, 2.3f, true);
        }

        // Incandescent gaping furnace-maw
        Vec2 mawPos = e.pos + fwd * (e.radius * 0.62f);
        float mawR = (charging || breathing) ? 8.2f + 1.8f * std::sin(t * 28.0f) : 4.8f;
        renderer_.fillCircle(mawPos, mawR * 1.45f, kOrange.withAlpha(0.35f));
        renderer_.fillCircle(mawPos, mawR, (charging || breathing) ? kWhite : kGold);
        renderer_.drawCircle(mawPos, mawR, kCrimson, 1.6f);

        // 3 clustered furnace eyes above the brow
        renderer_.drawAlienEye(e.pos - fwd * 2.0f + right * 6.5f, 3.6f, lookAngle, 0.20f,
                               rim, kGold, Color{0.05f, 0.01f, 0.0f, 1.0f});
        renderer_.drawAlienEye(e.pos - fwd * 2.0f - right * 6.5f, 3.6f, lookAngle, 0.20f,
                               rim, kGold, Color{0.05f, 0.01f, 0.0f, 1.0f});
        renderer_.drawAlienEye(e.pos - fwd * 7.0f, 4.1f, lookAngle, 0.18f,
                               rim, kCrimson, kWhite);
        break;
    }

    case EnemyType::PhaseWraith: {
        // PhaseWraith: dimensional entity that tears open rifts and warps across the arena
        const bool warping = (e.aiState == 1);
        const bool arriving = (e.aiState == 2);

        Color rim = flashing ? kWhite : (warping ? kViolet : kCyan);
        Color sec = flashing ? kWhite : kViolet;
        Color fill = flashing ? Color{1.0f, 1.0f, 1.0f, 0.35f} : Color{0.05f, 0.08f, 0.24f, 0.72f};

        // Destination rift beacon & spatial fracture line while folding space
        float scale = 1.0f;
        Vec2 drawPos = e.pos;
        if (warping) {
            float prog = 1.0f - clampf(e.aiTimer / 0.46f, 0.0f, 1.0f);
            scale = std::max(0.32f, 1.0f - prog * 0.68f);
            drawPos += Vec2{std::sin(t * 75.0f) * 3.5f, std::cos(t * 83.0f) * 3.5f};

            // Fractured spatial tether connecting origin and destination
            Vec2 mid = lerpVec(e.pos, e.dashTarget, 0.5f) +
                       Vec2{std::sin(t * 40.0f) * 28.0f, std::cos(t * 36.0f) * 28.0f};
            renderer_.drawBezier(e.pos, mid, mid, e.dashTarget,
                                 kCyan.withAlpha(0.35f + 0.4f * prog), 1.5f, true);

            // Swirling destination dimensional rift
            float portalR = 10.0f + 14.0f * prog;
            renderer_.drawGlowCircle(e.dashTarget, portalR, kCyan.withAlpha(0.75f), 2.0f);
            renderer_.drawGlowCircle(e.dashTarget, portalR * 0.58f, kViolet.withAlpha(0.85f), 1.6f);
            for (int k = 0; k < 4; ++k) {
                float ra = t * 6.5f + (kTwoPi * k) / 4.0f;
                Vec2 p0 = e.dashTarget + Vec2::fromAngle(ra) * (portalR * 1.35f);
                Vec2 p1 = e.dashTarget - Vec2::fromAngle(ra) * (portalR * 1.35f);
                renderer_.drawLine(p0, p1, kWhite.withAlpha(0.45f * prog), 1.2f);
            }
        } else if (arriving) {
            float prog = 1.0f - clampf(e.aiTimer / 0.40f, 0.0f, 1.0f);
            scale = 0.7f + 0.3f * prog;
        }

        const float R = e.radius * scale;

        // 4 detached phase-tendrils orbiting the shroud
        for (int k = 0; k < 4; ++k) {
            float a = e.angle + (kTwoPi * k) / 4.0f;
            Vec2 root = drawPos + Vec2::fromAngle(a) * (R * 1.08f);
            drawTentacle(root, a + 0.65f, R * 1.15f, 5.2f, 5.5f,
                         sec.withAlpha(0.82f), 1.5f, true);
        }

        // Ethereal distorted outer shroud
        std::vector<Vec2> shroud;
        constexpr int kPts = 12;
        shroud.reserve(kPts);
        for (int i = 0; i < kPts; ++i) {
            float a = -e.angle * 0.5f + (kTwoPi * i) / kPts;
            float r = R * (0.90f + 0.22f * std::sin(3.0f * a + t * 5.0f));
            shroud.push_back(drawPos + Vec2::fromAngle(a) * r);
        }
        renderer_.drawClosedBlob(shroud, rim, 2.1f, fill, true);

        // Counter-rotating dimensional halo crescent
        for (int k = 0; k < 2; ++k) {
            float ha = e.angle * 1.4f + k * kPi;
            Vec2 p0 = drawPos + Vec2::fromAngle(ha) * (R * 0.72f);
            Vec2 p1 = drawPos + Vec2::fromAngle(ha + 1.8f) * (R * 0.72f);
            Vec2 c1 = drawPos + Vec2::fromAngle(ha + 0.9f) * (R * 1.15f);
            renderer_.drawBezier(p0, c1, c1, p1, kWhite.withAlpha(0.65f), 1.4f, true);
        }

        // Twin vertically stacked cosmic slit eyes
        Vec2 up{0.0f, -1.0f};
        renderer_.drawAlienEye(drawPos + up * (R * 0.28f), 4.0f * scale, lookAngle, 0.16f,
                               rim, kCyan, Color{0.02f, 0.0f, 0.06f, 1.0f});
        renderer_.drawAlienEye(drawPos - up * (R * 0.28f), 3.3f * scale, lookAngle, 0.18f,
                               sec, kMagenta, Color{0.02f, 0.0f, 0.06f, 1.0f});
        break;
    }

    case EnemyType::Boss: {
        // THE UNBLINKING / Abyssal Leviathan: 8 writhing abyssal tentacles, shifting eldritch mantle,
        // 6 orbiting crown eyes, and a colossal unblinking central eye
        const bool enraged = (e.hp < e.maxHp * 0.5f);
        Color rim = flashing ? kWhite : (enraged ? kGold : kCrimson);
        Color accent = enraged ? kCrimson : kGold;
        Color fill = flashing ? Color{1.0f, 1.0f, 1.0f, 0.35f} : Color{0.18f, 0.02f, 0.07f, 0.84f};

        // 8 long writhing abyssal tentacles
        for (int k = 0; k < 8; ++k) {
            float baseA = e.angle * 0.6f + (kTwoPi * k) / 8.0f;
            Vec2 root = e.pos + Vec2::fromAngle(baseA) * (e.radius * 0.85f);
            float len = e.radius * (1.28f + 0.18f * std::sin(t * 2.5f + k));
            drawTentacle(root, baseA + std::sin(t * 1.8f + k * 0.9f) * 0.28f,
                         len, enraged ? 4.8f : 3.2f, 14.0f,
                         rim.withAlpha(0.85f), 2.5f, true);
        }

        // Massive shifting eldritch mantle
        std::vector<Vec2> mantle;
        constexpr int kPts = 18;
        mantle.reserve(kPts);
        for (int i = 0; i < kPts; ++i) {
            float a = e.angle * 0.3f + (kTwoPi * i) / kPts;
            float warp = 1.0f + 0.14f * std::sin(4.0f * a + t * 2.4f) +
                         0.09f * std::cos(7.0f * a - t * 3.1f);
            mantle.push_back(e.pos + Vec2::fromAngle(a) * (e.radius * warp));
        }
        renderer_.drawClosedBlob(mantle, rim, 2.8f, fill, true);

        // Rotating eldritch halo of 6 satellite eyes
        for (int k = 0; k < 6; ++k) {
            float oa = -e.angle * 1.25f + (kTwoPi * k) / 6.0f;
            Vec2 eyePos = e.pos + Vec2::fromAngle(oa) * (e.radius * 0.68f);
            renderer_.drawAlienEye(eyePos, 5.2f, lookAngle, 0.18f,
                                   accent, rim, Color{0.02f, 0.0f, 0.03f, 1.0f});
        }

        // Colossal Unblinking Central Eye
        float slit = 0.18f + 0.08f * std::sin(t * (enraged ? 9.0f : 3.5f));
        renderer_.drawAlienEye(e.pos, e.radius * 0.42f, lookAngle, slit,
                               accent, enraged ? kGold : kCrimson,
                               Color{0.03f, 0.0f, 0.04f, 1.0f});
        break;
    }
    }
}

void Game::renderHud() {
    // Top bar
    renderer_.fillRect(0.0f, 0.0f, Renderer::kLogicalWidth, 64.0f, Color{0.015f, 0.02f, 0.05f, 0.85f});

    // Score & Combo (Left)
    renderer_.drawText(L"SCORE  " + formatScore(score_), 44.0f, 10.0f, 320.0f, 32.0f,
                       kWhite, FontStyle::HudLarge, TextAlign::Left);

    std::wstring comboStr = L"COMBO x" + std::to_wstring(combo_);
    Color comboCol = (combo_ >= 8) ? kGold : (combo_ >= 4 ? kCyan : kMutedText);
    renderer_.drawText(comboStr, 44.0f, 38.0f, 140.0f, 22.0f, comboCol, FontStyle::HudSmall, TextAlign::Left);

    if (combo_ > 1) {
        float ratio = clampf(comboTimer_ / kComboDuration, 0.0f, 1.0f);
        renderer_.fillRect(160.0f, 46.0f, 110.0f, 6.0f, Color{0.2f, 0.25f, 0.35f, 0.6f});
        renderer_.fillRect(160.0f, 46.0f, 110.0f * ratio, 6.0f, comboCol);
    }

    // Wave (Center)
    std::wstring waveHud = endlessMode_
                               ? (L"ENDLESS " + std::to_wstring(wave_))
                               : (L"WAVE " + std::to_wstring(wave_) + L"/" + std::to_wstring(kFinalWave));
    renderer_.drawText(waveHud, 500.0f, 10.0f, 280.0f, 32.0f,
                       endlessMode_ ? kGold : kCyan, FontStyle::HudLarge, TextAlign::Center);

    // Boss HP Bar if present
    for (const auto& e : enemies_) {
        if (e.type == EnemyType::Boss) {
            float hpRatio = clampf(e.hp / e.maxHp, 0.0f, 1.0f);
            renderer_.fillRoundedRect(420.0f, 46.0f, 440.0f, 10.0f, 4.0f, Color{0.25f, 0.08f, 0.12f, 0.9f});
            renderer_.fillRoundedRect(420.0f, 46.0f, 440.0f * hpRatio, 10.0f, 4.0f, kCrimson);
            renderer_.drawRoundedRect(420.0f, 46.0f, 440.0f, 10.0f, 4.0f, kGold.withAlpha(0.7f), 1.2f);
            break;
        }
    }

    // Shields / Dash / Nova (Right)
    // Shield pips
    float pipStartX = 870.0f;
    renderer_.drawText(L"SHIELD", pipStartX - 75.0f, 12.0f, 70.0f, 24.0f, kMutedText, FontStyle::HudSmall, TextAlign::Right);
    for (int i = 0; i < player_.maxHp; ++i) {
        float px = pipStartX + i * 24.0f;
        Color c = (i < player_.hp) ? kCyan : Color{0.22f, 0.28f, 0.4f, 0.45f};
        renderer_.fillRoundedRect(px, 16.0f, 18.0f, 14.0f, 3.0f, c);
    }

    // Dash meter
    float dashReady = 1.0f - clampf(player_.dashCooldown / player_.dashMaxCooldown, 0.0f, 1.0f);
    renderer_.drawText(L"DASH", 870.0f, 39.0f, 52.0f, 20.0f, kMutedText, FontStyle::HudSmall, TextAlign::Left);
    renderer_.fillRect(922.0f, 46.0f, 95.0f, 6.0f, Color{0.18f, 0.22f, 0.32f, 0.7f});
    renderer_.fillRect(922.0f, 46.0f, 95.0f * dashReady, 6.0f, dashReady >= 0.99f ? kCyan : kMutedText);

    // Nova meter
    float novaRatio = clampf(player_.novaCharge / 100.0f, 0.0f, 1.0f);
    Color novaCol = (novaRatio >= 1.0f) ? kGold : kViolet;
    renderer_.drawText(novaRatio >= 1.0f ? L"NOVA [Q]" : L"NOVA", 1035.0f, 39.0f, 82.0f, 20.0f,
                       novaCol, FontStyle::HudSmall, TextAlign::Left);
    renderer_.fillRect(1122.0f, 46.0f, 114.0f, 6.0f, Color{0.18f, 0.22f, 0.32f, 0.7f});
    renderer_.fillRect(1122.0f, 46.0f, 114.0f * novaRatio, 6.0f, novaCol);

    // Mute badge
    if (audio_.isMuted()) {
        renderer_.drawText(L"MUTED [M]", 1140.0f, 12.0f, 96.0f, 22.0f, kOrange, FontStyle::HudSmall, TextAlign::Right);
    }
}

void Game::renderTitleScreen() {
    // Decorative orbiting neon rings behind title
    Vec2 center{640.0f, 145.0f};
    renderer_.drawRegularPolygon(center, 96.0f, 6, time_ * 0.45f, kCyan.withAlpha(0.25f), 2.0f, {}, true);
    renderer_.drawRegularPolygon(center, 72.0f, 4, -time_ * 0.65f, kMagenta.withAlpha(0.28f), 2.0f, {}, true);

    renderer_.drawText(L"SPACE//BR3AKER", 140.0f, 75.0f, 1000.0f, 86.0f,
                       kCyan, FontStyle::Title, TextAlign::Center);
    renderer_.drawText(L"NEON ARENA SURVIVAL", 240.0f, 162.0f, 800.0f, 34.0f,
                       kMutedText, FontStyle::Body, TextAlign::Center);

    // Controls card (left)
    renderer_.fillRoundedRect(110.0f, 232.0f, 490.0f, 255.0f, 12.0f, Color{0.04f, 0.06f, 0.13f, 0.88f});
    renderer_.drawRoundedRect(110.0f, 232.0f, 490.0f, 255.0f, 12.0f, kCyan.withAlpha(0.45f), 1.5f);
    renderer_.drawText(L"CONTROLS", 138.0f, 246.0f, 400.0f, 34.0f, kCyan, FontStyle::Heading, TextAlign::Left);
    renderer_.drawText(
        L"WASD / Arrows    Move Ship\n"
        L"Mouse            Aim Crosshair\n"
        L"Left Click/Space Fire Cannons\n"
        L"Shift / R-Click  Phase Dash (Invulnerable)\n"
        L"Q / E            Unleash Nova Pulse (100%)\n"
        L"Esc / P          Pause   |   M   Mute SFX",
        138.0f, 290.0f, 440.0f, 180.0f, kWhite, FontStyle::Body, TextAlign::Left);

    // High Scores card (right)
    renderer_.fillRoundedRect(680.0f, 232.0f, 490.0f, 255.0f, 12.0f, Color{0.04f, 0.06f, 0.13f, 0.88f});
    renderer_.drawRoundedRect(680.0f, 232.0f, 490.0f, 255.0f, 12.0f, kGold.withAlpha(0.45f), 1.5f);
    renderer_.drawText(L"HIGH SCORES", 708.0f, 246.0f, 400.0f, 34.0f, kGold, FontStyle::Heading, TextAlign::Left);

    if (highScores_.empty()) {
        renderer_.drawText(L"No runs recorded yet.\nBe the first to break the void!",
                           708.0f, 312.0f, 430.0f, 80.0f, kMutedText, FontStyle::Body, TextAlign::Left);
    } else {
        for (size_t i = 0; i < highScores_.size(); ++i) {
            float y = 296.0f + static_cast<float>(i) * 34.0f;
            std::wstring leftTxt = L"#" + std::to_wstring(i + 1) + L"   " + formatScore(highScores_[i].score);
            std::wstring rightTxt = L"WAVE " + std::to_wstring(highScores_[i].wave);
            Color rowCol = (i == 0) ? kGold : kWhite;
            renderer_.drawText(leftTxt, 708.0f, y, 260.0f, 30.0f, rowCol, FontStyle::HudSmall, TextAlign::Left);
            renderer_.drawText(rightTxt, 975.0f, y, 160.0f, 30.0f, kMutedText, FontStyle::HudSmall, TextAlign::Right);
        }
    }

    // Play Button
    RectF playBtn{500.0f, 535.0f, 280.0f, 58.0f};
    bool hoverPlay = playBtn.contains(lastMousePos_);
    renderer_.fillRoundedRect(playBtn.x, playBtn.y, playBtn.w, playBtn.h, 12.0f,
                              hoverPlay ? kCyan.withAlpha(0.28f) : Color{0.05f, 0.12f, 0.22f, 0.92f});
    renderer_.drawRoundedRect(playBtn.x, playBtn.y, playBtn.w, playBtn.h, 12.0f,
                              hoverPlay ? kWhite : kCyan, 2.2f);
    renderer_.drawText(L"LAUNCH MISSION", playBtn.x, playBtn.y, playBtn.w, playBtn.h,
                       kWhite, FontStyle::Heading, TextAlign::Center);
    renderer_.drawText(L"Press ENTER or Click to Start", 440.0f, 602.0f, 400.0f, 28.0f,
                       kMutedText, FontStyle::Small, TextAlign::Center);

    // Mute button top-right
    RectF muteBtn{1110.0f, 22.0f, 140.0f, 36.0f};
    renderer_.fillRoundedRect(muteBtn.x, muteBtn.y, muteBtn.w, muteBtn.h, 8.0f, Color{0.05f, 0.08f, 0.16f, 0.85f});
    renderer_.drawRoundedRect(muteBtn.x, muteBtn.y, muteBtn.w, muteBtn.h, 8.0f,
                              audio_.isMuted() ? kOrange : kCyan.withAlpha(0.5f), 1.5f);
    renderer_.drawText(audio_.isMuted() ? L"SFX: OFF [M]" : L"SFX: ON [M]",
                       muteBtn.x, muteBtn.y, muteBtn.w, muteBtn.h, kWhite, FontStyle::HudSmall, TextAlign::Center);
}

void Game::renderPauseOverlay() {
    renderer_.fillRect(0.0f, 0.0f, Renderer::kLogicalWidth, Renderer::kLogicalHeight, Color{0.01f, 0.015f, 0.03f, 0.72f});
    renderer_.fillRoundedRect(440.0f, 200.0f, 400.0f, 320.0f, 14.0f, Color{0.04f, 0.06f, 0.13f, 0.96f});
    renderer_.drawRoundedRect(440.0f, 200.0f, 400.0f, 320.0f, 14.0f, kCyan, 2.0f);
    renderer_.drawText(L"PAUSED", 440.0f, 220.0f, 400.0f, 54.0f, kCyan, FontStyle::Heading, TextAlign::Center);

    auto drawBtn = [&](float y, const std::wstring& label, Color border) {
        RectF r{510.0f, y, 260.0f, 50.0f};
        bool hover = r.contains(lastMousePos_);
        renderer_.fillRoundedRect(r.x, r.y, r.w, r.h, 10.0f,
                                  hover ? border.withAlpha(0.25f) : Color{0.06f, 0.09f, 0.18f, 0.9f});
        renderer_.drawRoundedRect(r.x, r.y, r.w, r.h, 10.0f, hover ? kWhite : border, 1.8f);
        renderer_.drawText(label, r.x, r.y, r.w, r.h, kWhite, FontStyle::Body, TextAlign::Center);
    };

    drawBtn(300.0f, L"RESUME  [ESC]", kCyan);
    drawBtn(366.0f, L"RESTART RUN", kGold);
    drawBtn(432.0f, L"TITLE SCREEN", kMagenta);
}

void Game::renderUpgradeOverlay() {
    renderer_.fillRect(0.0f, 0.0f, Renderer::kLogicalWidth, Renderer::kLogicalHeight, Color{0.01f, 0.015f, 0.03f, 0.78f});
    renderer_.drawText(L"CHOOSE SYSTEM UPGRADE", 240.0f, 120.0f, 800.0f, 54.0f, kGold, FontStyle::Heading, TextAlign::Center);
    renderer_.drawText(L"Click a module or press [1] [2] [3]", 240.0f, 170.0f, 800.0f, 30.0f,
                       kMutedText, FontStyle::Body, TextAlign::Center);

    for (int i = 0; i < static_cast<int>(currentCards_.size()); ++i) {
        const auto& card = currentCards_[i];
        float cx = 190.0f + i * 310.0f;
        RectF r{cx, 225.0f, 280.0f, 300.0f};
        bool hover = r.contains(lastMousePos_);

        renderer_.fillRoundedRect(r.x, r.y, r.w, r.h, 14.0f,
                                  hover ? card.accent.withAlpha(0.18f) : Color{0.04f, 0.06f, 0.13f, 0.95f});
        renderer_.drawRoundedRect(r.x, r.y, r.w, r.h, 14.0f, hover ? kWhite : card.accent, hover ? 2.8f : 2.0f);

        renderer_.drawText(L"[" + std::to_wstring(i + 1) + L"]", r.x, r.y + 18.0f, r.w, 30.0f,
                           card.accent, FontStyle::HudLarge, TextAlign::Center);
        renderer_.drawRegularPolygon({r.x + r.w * 0.5f, r.y + 100.0f}, 28.0f, 6, time_ * 1.2f + i,
                                     card.accent, 2.2f, card.accent.withAlpha(0.22f), true);
        renderer_.drawText(card.title, r.x + 16.0f, r.y + 148.0f, r.w - 32.0f, 44.0f,
                           kWhite, FontStyle::Body, TextAlign::Center);
        renderer_.drawText(card.subtitle, r.x + 18.0f, r.y + 200.0f, r.w - 36.0f, 80.0f,
                           kMutedText, FontStyle::Small, TextAlign::Center);
    }
}

void Game::renderVictoryOverlay() {
    renderer_.fillRect(0.0f, 0.0f, Renderer::kLogicalWidth, Renderer::kLogicalHeight, Color{0.01f, 0.02f, 0.04f, 0.80f});
    renderer_.fillRoundedRect(340.0f, 130.0f, 600.0f, 460.0f, 16.0f, Color{0.04f, 0.065f, 0.14f, 0.96f});
    renderer_.drawRoundedRect(340.0f, 130.0f, 600.0f, 460.0f, 16.0f, kGold, 2.6f);

    renderer_.drawText(L"SECTOR LIBERATED!", 340.0f, 155.0f, 600.0f, 58.0f, kGold, FontStyle::Heading, TextAlign::Center);
    renderer_.drawText(L"ALL 20 WAVES CLEARED  //  THE UNBLINKING OVERLORD VANQUISHED",
                       340.0f, 210.0f, 600.0f, 30.0f, kCyan, FontStyle::Body, TextAlign::Center);

    if (newRecord_) {
        renderer_.drawText(L"★ NEW HIGH SCORE! ★", 340.0f, 248.0f, 600.0f, 30.0f, kGold, FontStyle::Body, TextAlign::Center);
    }

    renderer_.drawText(L"SCORE:  " + formatScore(score_), 340.0f, 295.0f, 600.0f, 40.0f,
                       kWhite, FontStyle::HudLarge, TextAlign::Center);

    if (!highScores_.empty()) {
        uint64_t best = std::max(score_, highScores_.front().score);
        renderer_.drawText(L"BEST RECORD:  " + formatScore(best),
                           340.0f, 345.0f, 600.0f, 30.0f, kMutedText, FontStyle::HudSmall, TextAlign::Center);
    }

    renderer_.drawText(L"Ready for harder waves? Keep your upgrades and push on!",
                       360.0f, 388.0f, 560.0f, 28.0f, kMutedText, FontStyle::Small, TextAlign::Center);

    auto drawBtn = [&](RectF r, const std::wstring& label, Color border) {
        bool hover = r.contains(lastMousePos_);
        renderer_.fillRoundedRect(r.x, r.y, r.w, r.h, 10.0f,
                                  hover ? border.withAlpha(0.26f) : Color{0.06f, 0.09f, 0.18f, 0.92f});
        renderer_.drawRoundedRect(r.x, r.y, r.w, r.h, 10.0f, hover ? kWhite : border, 2.2f);
        renderer_.drawText(label, r.x, r.y, r.w, r.h, kWhite, FontStyle::Body, TextAlign::Center);
    };

    drawBtn({460.0f, 435.0f, 360.0f, 54.0f}, L"CONTINUE ENDLESS  [ENTER]", kGold);
    drawBtn({425.0f, 505.0f, 200.0f, 48.0f}, L"NEW MISSION", kCyan);
    drawBtn({655.0f, 505.0f, 200.0f, 48.0f}, L"TITLE MENU", kMagenta);
}

void Game::renderGameOverOverlay() {
    renderer_.fillRect(0.0f, 0.0f, Renderer::kLogicalWidth, Renderer::kLogicalHeight, Color{0.015f, 0.01f, 0.025f, 0.80f});
    renderer_.fillRoundedRect(360.0f, 150.0f, 560.0f, 430.0f, 16.0f, Color{0.045f, 0.055f, 0.12f, 0.96f});
    renderer_.drawRoundedRect(360.0f, 150.0f, 560.0f, 430.0f, 16.0f, kCrimson, 2.4f);

    renderer_.drawText(L"SHIP DESTROYED", 360.0f, 175.0f, 560.0f, 58.0f, kCrimson, FontStyle::Heading, TextAlign::Center);
    if (newRecord_) {
        renderer_.drawText(L"★ NEW HIGH SCORE! ★", 360.0f, 228.0f, 560.0f, 32.0f, kGold, FontStyle::Body, TextAlign::Center);
    }

    renderer_.drawText(L"FINAL SCORE:  " + formatScore(score_), 360.0f, 280.0f, 560.0f, 40.0f,
                       kWhite, FontStyle::HudLarge, TextAlign::Center);
    std::wstring waveLabel = endlessMode_
                                 ? (L"ENDLESS WAVE REACHED:  " + std::to_wstring(wave_))
                                 : (L"WAVE REACHED:  " + std::to_wstring(wave_) + L" / " + std::to_wstring(kFinalWave));
    renderer_.drawText(waveLabel, 360.0f, 328.0f, 560.0f, 34.0f,
                       kCyan, FontStyle::Body, TextAlign::Center);

    if (!highScores_.empty()) {
        renderer_.drawText(L"BEST RECORD:  " + formatScore(highScores_.front().score) +
                               L"  (Wave " + std::to_wstring(highScores_.front().wave) + L")",
                           360.0f, 376.0f, 560.0f, 30.0f, kGold, FontStyle::HudSmall, TextAlign::Center);
    }

    auto drawBtn = [&](float x, const std::wstring& label, Color border) {
        RectF r{x, 505.0f, 190.0f, 52.0f};
        bool hover = r.contains(lastMousePos_);
        renderer_.fillRoundedRect(r.x, r.y, r.w, r.h, 10.0f,
                                  hover ? border.withAlpha(0.25f) : Color{0.06f, 0.09f, 0.18f, 0.9f});
        renderer_.drawRoundedRect(r.x, r.y, r.w, r.h, 10.0f, hover ? kWhite : border, 2.0f);
        renderer_.drawText(label, r.x, r.y, r.w, r.h, kWhite, FontStyle::Body, TextAlign::Center);
    };

    drawBtn(440.0f, L"RETRY [ENTER]", kCyan);
    drawBtn(650.0f, L"TITLE MENU", kMagenta);
}

void Game::renderCrosshair(Vec2 pos) {
    renderer_.resetTransform();
    Color c = (state_ == GameState::Playing) ? kCyan : kWhite.withAlpha(0.85f);
    renderer_.drawCircle(pos, 10.0f, c.withAlpha(0.75f), 1.5f);
    renderer_.drawLine({pos.x - 15.0f, pos.y}, {pos.x - 6.0f, pos.y}, c, 1.5f);
    renderer_.drawLine({pos.x + 6.0f, pos.y}, {pos.x + 15.0f, pos.y}, c, 1.5f);
    renderer_.drawLine({pos.x, pos.y - 15.0f}, {pos.x, pos.y - 6.0f}, c, 1.5f);
    renderer_.drawLine({pos.x, pos.y + 6.0f}, {pos.x, pos.y + 15.0f}, c, 1.5f);
    renderer_.fillCircle(pos, 2.0f, kWhite);
}

} // namespace vb
