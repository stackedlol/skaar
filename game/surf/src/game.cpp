// This file is part of Skaar. GPLv2 or later.
#include "game.h"

#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "maps.h"

namespace surf {
namespace {

bool Inside(const Vec3& origin, const Zone& z) {
    Vec3 mn = origin + Player::kMins, mx = origin + Player::kMaxs;
    return mx.x > z.mins.x && mn.x < z.maxs.x && mx.y > z.mins.y && mn.y < z.maxs.y && mx.z > z.mins.z && mn.z < z.maxs.z;
}

float WrapAngle(float a) {
    while (a > kPi) a -= 2 * kPi;
    while (a < -kPi) a += 2 * kPi;
    return a;
}

double InspectLength(ItemKind k) {
    switch (k) {
        case ItemKind::Balisong: return 1.6;
        case ItemKind::Karambit:
        case ItemKind::Talon: return 1.5;
        case ItemKind::PouchTin: return 2.4;
        case ItemKind::BoxMod:
        case ItemKind::PodVape:
        case ItemKind::ERig:
        case ItemKind::Bong:
        case ItemKind::GlassPipe: return 3.2;  // a hit, then the cloud
        default: return 1.7;
    }
}

const Rgb kWhite = MakeRgb(250, 248, 255);
const Rgb kDim = MakeRgb(200, 196, 214);
const Rgb kCyan = MakeRgb(90, 225, 230);
const Rgb kMagenta = MakeRgb(240, 90, 200);
const Rgb kGold = MakeRgb(255, 210, 100);
const Rgb kGreen = MakeRgb(90, 220, 120);

}  // namespace

std::string FormatTime(double seconds, bool millis) {
    if (seconds < 0) seconds = 0;
    int total = static_cast<int>(seconds);
    int m = total / 60, s = total % 60;
    char buf[32];
    if (millis) {
        std::snprintf(buf, sizeof buf, "%d:%02d.%03d", m, s, static_cast<int>((seconds - total) * 1000));
    } else {
        std::snprintf(buf, sizeof buf, "%d:%02d.%02d", m, s, static_cast<int>((seconds - total) * 100));
    }
    return buf;
}

Game::Game(const Options& opt) : opt_(opt), fullHud_(opt.fullHud) {
    rng_ ^= static_cast<uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count());
    const auto& maps = Maps();
    ghosts_.resize(maps.size());
    best_.assign(maps.size(), -1.0);
    LoadSave();
    if (opt_.startMap >= 0 && opt_.startMap < static_cast<int>(maps.size())) {
        StartMap(opt_.startMap);
    } else {
        mode_ = Mode::Menu;
    }
}

MoveParams Game::Params(const Map& m) const { return ParamsFor(m); }

void Game::Click() {
    if (mode_ == Mode::Menu) StartMap(menuSel_);
}

const Map& Game::CurrentMap() const { return Maps()[static_cast<size_t>(mode_ == Mode::Menu ? menuSel_ : map_)]; }

void Game::StartMap(int index) {
    map_ = index;
    menuSel_ = index;
    mode_ = Mode::Play;
    Restart();
    if (!shownControls_ && !opt_.autopilot && opt_.hints) {
        shownControls_ = true;
        Message("WASD  SPACE  MOUSE", "Q ITEM  F INSPECT  H HUD", kWhite, 5);
    }
}

void Game::Restart() {
    const Map& m = Maps()[static_cast<size_t>(map_)];
    bot_ = BotState{};
    checkpoint_ = 0;
    checkpointsHit_ = 0;
    run_ = Run::Ready;
    runTime_ = 0;
    trail_.clear();
    maxSpeed_ = 0;
    accum_ = 0;
    Respawn(0);
    yaw_ = m.spawns[0].yaw;
    pitch_ = 0;
    NextItem(true);
}

void Game::Respawn(int spawn) {
    const Map& m = Maps()[static_cast<size_t>(map_)];
    const Spawn& s = m.spawns[static_cast<size_t>(spawn)];
    pl_ = Player{};
    pl_.origin = s.pos;
    if (spawn > 0) pl_.velocity = Vec3{std::cos(s.yaw), std::sin(s.yaw), 0} * 420.0f;
    prev_ = pl_;
    yaw_ = s.yaw;
    pitch_ = spawn > 0 ? -12 * kDeg : 0;
    landDip_ = 0;
}

void Game::NextItem(bool random) {
    int n = static_cast<int>(ItemKind::Count);
    int next;
    if (random) {
        rng_ ^= rng_ << 13;
        rng_ ^= rng_ >> 17;
        rng_ ^= rng_ << 5;
        next = static_cast<int>(rng_ % static_cast<uint32_t>(n));
    } else {
        next = (static_cast<int>(item_) + 1) % n;
    }
    item_ = static_cast<ItemKind>(next);
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    finish_ = static_cast<Finish>(rng_ % static_cast<uint32_t>(Finish::Count));
    itemT_ = 0;
    inspectT_ = -1;
    if (!random) Message(ItemName(item_, finish_), "", kWhite, 1.6);
}

void Game::Message(std::string a, std::string b, Rgb color, double seconds) {
    msgA_ = std::move(a);
    msgB_ = std::move(b);
    msgColor_ = color;
    msgUntil_ = time_ + seconds;
}

float Game::Speed() const { return Length2D(pl_.velocity); }

Rgb Game::SpeedColor() const {
    float s = Speed();
    if (s < 450) return kWhite;
    if (s < 900) return MixRgb(kWhite, kCyan, (s - 450) / 450);
    if (s < 1500) return MixRgb(kCyan, kMagenta, (s - 900) / 600);
    return MixRgb(kMagenta, kGold, Clamp((s - 1500) / 800, 0, 1));
}

void Game::Update(double dt, const Input& in) {
    dt = std::min(dt, 0.1);
    time_ += dt;
    if (in.hudStyle) fullHud_ = !fullHud_;
    if (opt_.agentPanel) {
        agent_.Poll();
        if (agent_.TakeFinished() && mode_ == Mode::Play) Message("CLAUDE IS DONE", "YOUR TURN", kGreen, 4);
    }
    const auto& maps = Maps();
    const int mapCount = static_cast<int>(maps.size());

    if (mode_ == Mode::Menu) {
        if (in.up) menuSel_ = (menuSel_ + mapCount - 1) % mapCount;
        if (in.down) menuSel_ = (menuSel_ + 1) % mapCount;
        if (in.pick >= 0 && in.pick < mapCount) {
            StartMap(in.pick);
            return;
        }
        if (in.confirm) {
            StartMap(menuSel_);
            return;
        }
        if (in.back) quit_ = true;
        return;
    }
    if (paused_) return;

    if (opt_.autopilot && run_ == Run::Done && time_ - doneAt_ > 4.0) Restart();
    if (in.back) {
        mode_ = Mode::Menu;
        menuSel_ = map_;
        return;
    }
    if (in.restart) Restart();
    if (in.nextItem) NextItem(false);
    if (in.inspect && inspectT_ < 0 && itemT_ > 0.3) inspectT_ = 0;

    // Look. Mouse deltas come in already scaled; keys turn at a fixed rate.
    float keyYaw = static_cast<float>(in.hold[kTurnLeft] - in.hold[kTurnRight]) * opt_.turnSpeed * static_cast<float>(dt);
    float keyPitch = static_cast<float>(in.hold[kLookUp] - in.hold[kLookDown]) * opt_.turnSpeed * 0.6f * static_cast<float>(dt);
    float dyaw = in.yaw + keyYaw;
    yaw_ = WrapAngle(yaw_ + dyaw);
    pitch_ = Clamp(pitch_ + in.pitch + keyPitch, -89 * kDeg, 89 * kDeg);
    yawRate_ += (dyaw / static_cast<float>(std::max(dt, 1e-4)) - yawRate_) * std::min(1.0f, static_cast<float>(dt) * 12);

    accum_ += dt;
    if (accum_ > 0.25) accum_ = 0.25;
    while (accum_ >= kTick) {
        prev_ = pl_;
        Tick(in);
        accum_ -= kTick;
    }

    // Viewmodel motion.
    float fdt = static_cast<float>(dt);
    itemT_ += dt;
    if (inspectT_ >= 0) {
        inspectT_ += dt;
        if (inspectT_ > InspectLength(item_)) inspectT_ = -1;
    }
    float speed = Speed();
    if (pl_.onGround) bobPhase_ += fdt * speed * 0.035f;
    swayYaw_ += (Clamp(yawRate_ * 0.014f, -0.18f, 0.18f) - swayYaw_) * std::min(1.0f, fdt * 9);
    swayPitch_ += (Clamp(-pl_.velocity.z * 0.00005f, -0.08f, 0.08f) - swayPitch_) * std::min(1.0f, fdt * 6);
    float side = mode_ == Mode::Play ? Clamp(moveSide_, -1.0f, 1.0f) : 0.0f;
    roll_ += (side * 1.2f * kDeg - roll_) * std::min(1.0f, fdt * 8);
    lean_ += (side * 7.0f * kDeg - lean_) * std::min(1.0f, fdt * 6);
    landDip_ *= std::exp(-fdt * 9);
    // Wider view the faster you go; eases in and out so it never snaps.
    float boostTarget = 14.0f * Smoothstep(450.0f, 2400.0f, speed);
    fovBoost_ += (boostTarget - fovBoost_) * std::min(1.0f, fdt * 2.5f);
}

void Game::Tick(const Input& in) {
    const Map& m = Maps()[static_cast<size_t>(map_)];
    const MoveParams mp = Params(m);
    MoveInput mi;
    mi.forward = static_cast<float>(in.hold[kForward] - in.hold[kBack]);
    mi.side = static_cast<float>(in.hold[kRight] - in.hold[kLeft]);
    mi.jump = in.hold[kJump];
    mi.yaw = yaw_;
    if (opt_.autopilot) Autopilot(mi);
    moveSide_ = mi.side;
    bool wasGround = pl_.onGround;
    PlayerMove(m, mp, mi, static_cast<float>(kTick), pl_);
    if (pl_.onGround && !wasGround) landDip_ = std::min(0.03f, pl_.landSpeed * 0.00004f);
    ++tickCount_;

    bool startNow = false;
    for (const Zone& z : m.zones) {
        if (!Inside(pl_.origin, z)) continue;
        switch (z.kind) {
            case ZoneKind::Start:
                startNow = true;
                break;
            case ZoneKind::Checkpoint:
                if (run_ == Run::Running && z.stage > checkpoint_) {
                    checkpoint_ = z.stage;
                    ++checkpointsHit_;
                    Message("CHECKPOINT " + std::to_string(checkpointsHit_), FormatTime(runTime_, false), kCyan, 1.4);
                }
                break;
            case ZoneKind::End:
                if (run_ == Run::Running) FinishRun();
                break;
            case ZoneKind::Kill:
                Respawn(checkpoint_);
                return;
        }
    }
    if (startNow) {
        if (run_ != Run::Ready) {
            run_ = Run::Ready;
            runTime_ = 0;
            checkpoint_ = 0;
            checkpointsHit_ = 0;
        }
    } else if (inStart_ && run_ == Run::Ready) {
        run_ = Run::Running;
        runTime_ = 0;
        trail_.clear();
        maxSpeed_ = 0;
    }
    inStart_ = startNow;

    if (pl_.origin.z < m.killZ) {
        Respawn(run_ == Run::Running ? checkpoint_ : 0);
        if (checkpoint_ == 0 && run_ == Run::Running) {
            run_ = Run::Ready;
            runTime_ = 0;
        }
        Message("BAIL", checkpoint_ > 0 ? "BACK TO THE LAST CHECKPOINT" : "BACK TO THE START", kDim, 1.0);
        return;
    }

    if (run_ == Run::Running) {
        runTime_ += kTick;
        maxSpeed_ = std::max(maxSpeed_, Speed());
        if (tickCount_ % (128 / kGhostRate) == 0) trail_.push_back({pl_.origin, yaw_, pitch_});
    }
}

// The demo: the bot moves, the camera follows its line smoothly.
void Game::Autopilot(MoveInput& mi) {
    const Map& m = Maps()[static_cast<size_t>(map_)];
    BotThink(m, Params(m), pl_, bot_, mi);
    if (run_ == Run::Done) mi = MoveInput{};
    float look = mi.yaw;
    if (!m.route.empty()) {  // bhop: the bot's strafe yaw zigzags; look where it's going instead
        float speed = Length2D(pl_.velocity);
        look = speed > 60 ? std::atan2(pl_.velocity.y, pl_.velocity.x) : mi.yaw - kPi / 2 * (mi.side != 0);
        if (pl_.onGround && mi.forward > 0) look = mi.yaw;
    }
    yaw_ = WrapAngle(yaw_ + WrapAngle(look - yaw_) * (m.route.empty() ? 0.25f : 0.06f));
    pitch_ += (-8 * kDeg - pitch_) * 0.05f;
}

// Every finished run counts. A new best is saved, and its line becomes the ghost.
void Game::FinishRun() {
    run_ = Run::Done;
    doneAt_ = time_;
    const Map& m = Maps()[static_cast<size_t>(map_)];
    const double t = runTime_;
    char top[64];
    std::snprintf(top, sizeof top, "TOP SPEED %d", static_cast<int>(maxSpeed_));
    double& best = best_[static_cast<size_t>(map_)];
    if (best < 0 || t < best) {
        const double old = best;
        best = t;
        ghosts_[static_cast<size_t>(map_)] = trail_;
        SaveBest();
        if (!opt_.dataDir.empty()) SaveGhost(trail_, t, (std::filesystem::path(opt_.dataDir) / ("ghost_" + m.id + ".clip")).string());
        Message("NEW BEST " + FormatTime(t, true), (old < 0 ? std::string() : "-" + FormatTime(old - t, true) + "  ") + top, kGold, 5);
    } else {
        Message(FormatTime(t, true), "+" + FormatTime(t - best, true) + "  " + top, kCyan, 5);
    }
}

void Game::View(SceneView& sv) const {
    const Map& m = CurrentMap();
    sv.time = static_cast<float>(time_);
    float hfov = std::min(150.0f, opt_.fov + (mode_ == Mode::Play ? fovBoost_ : 0.0f));
    float vfov = 2.0f * std::atan(std::tan(hfov * 0.5f * kDeg) * 0.75f);
    sv.cam.vfov = vfov;
    if (mode_ == Mode::Menu) {
        float a = static_cast<float>(time_) * 0.07f;
        Vec3 c = m.attractCenter;
        sv.cam.pos = c + Vec3{std::cos(a) * m.attractRadius, std::sin(a) * m.attractRadius, 260};
        Vec3 d = c - sv.cam.pos;
        sv.cam.yaw = std::atan2(d.y, d.x);
        sv.cam.pitch = std::atan2(d.z, Length2D(d)) + 0.12f;
        sv.cam.roll = 0;
        sv.viewmodel = false;
        sv.ghost = false;
        return;
    }
    float alpha = static_cast<float>(accum_ / kTick);
    Vec3 origin = Lerp(prev_.origin, pl_.origin, alpha);
    sv.cam.pos = origin + Vec3{0, 0, Player::kEyeHeight - landDip_ * 250};
    sv.cam.yaw = yaw_;
    sv.cam.pitch = pitch_;
    sv.cam.roll = roll_;
    sv.viewmodel = true;
    ViewmodelPose& vp = sv.vm;
    vp.item = item_;
    vp.finish = finish_;
    vp.raise = Smoothstep(0.0f, 0.35f, static_cast<float>(itemT_));
    vp.drawn = static_cast<float>(itemT_);
    vp.inspect = inspectT_ >= 0 ? static_cast<float>(inspectT_ / InspectLength(item_)) : -1;
    vp.time = static_cast<float>(time_);
    // The blade catches the light: as it comes up, mid inspect, and now and then while you hold it.
    {
        auto bump = [](double t, double a, double b) { return t > a && t < b ? std::sin((t - a) / (b - a) * kPi) : 0.0; };
        double g = bump(itemT_, 0.3, 0.62);
        if (inspectT_ >= 0) g = std::max(g, bump(inspectT_ / InspectLength(item_), 0.42, 0.68));
        g = std::max(g, 0.7 * bump(std::fmod(time_, 7.0), 0.0, 0.3));
        vp.glint = static_cast<float>(g);
    }
    sv.velocity = pl_.velocity;
    sv.speedFx = paused_ ? 0.0f : Smoothstep(900.0f, 2300.0f, Speed());
    float speed = std::min(1.0f, Speed() / 250.0f);
    float bob = pl_.onGround ? speed : 0;
    // Walk bob, a slow breath, lag when turning, and a pull back at speed.
    float t = static_cast<float>(time_);
    float fast = Clamp(Speed() / 2500.0f, 0.0f, 1.0f);
    vp.offset = Vec3{std::sin(bobPhase_) * 0.006f * bob - swayYaw_ * 0.06f,
                     -std::fabs(std::cos(bobPhase_)) * 0.006f * bob - landDip_ + std::sin(t * 2.1f) * 0.0018f - fast * 0.012f,
                     fast * 0.01f};
    vp.swayYaw = swayYaw_;
    vp.swayPitch = swayPitch_ + std::sin(t * 1.05f) * 0.01f;
    vp.roll = -roll_ * 2 - lean_;

    const auto& ghost = ghosts_[static_cast<size_t>(map_)];
    sv.ghost = false;
    if (run_ == Run::Running && ghost.size() > 1) {
        double f = runTime_ * kGhostRate;
        size_t i = static_cast<size_t>(f);
        if (i + 1 < ghost.size()) {
            float t = static_cast<float>(f - static_cast<double>(i));
            sv.ghost = true;
            sv.ghostOrigin = Lerp(ghost[i].pos, ghost[i + 1].pos, t);
            sv.ghostYaw = ghost[i].yaw;
        }
    }
}

// The clean HUD, minimal on purpose: a small timer up top, a dot, the speed under it. Splits and results flash as one small line under the timer. On bright maps the text is dark.
void Game::BuildCleanHud(Hud& hud) const {
    const Map& m = CurrentMap();
    const bool light = Luma(m.pal.fog) > 200;
    const Rgb ink = light ? MakeRgb(70, 70, 76) : MakeRgb(236, 234, 240);
    const Rgb dim = light ? MakeRgb(130, 130, 138) : MakeRgb(176, 172, 190);
    hud.clean = true;
    hud.lightBg = light;
    hud.crosshair = true;

    Rgb timeColor = run_ == Run::Done ? (light ? MakeRgb(176, 120, 20) : kGold) : (run_ == Run::Ready ? dim : ink);
    hud.texts.push_back({0.5f, 0.07f, 0, 1, timeColor, FormatTime(runTime_, false)});
    char speed[32];
    std::snprintf(speed, sizeof speed, "%.2f", static_cast<double>(Speed()));
    hud.texts.push_back({0.5f, 0.545f, 0, 1, ink, speed});

    if (time_ < msgUntil_) {
        Rgb c = msgColor_ == kWhite || msgColor_ == kCyan ? ink : msgColor_;
        if (light && msgColor_ == kGold) c = MakeRgb(176, 120, 20);
        hud.texts.push_back({0.5f, 0.11f, 0, 1, c, msgB_.empty() ? msgA_ : msgA_ + "  " + msgB_});
    }
    AgentLines(hud, 0.05f, 0.91f, -1);
    if (paused_) {
        hud.dim = 0.4f;
        hud.lightBg = false;
        hud.texts.push_back({0.5f, 0.5f, 0, 2, kWhite, "PAUSED"});
        hud.texts.push_back({0.5f, 0.57f, 0, 1, kDim, status_.empty() ? "CLICK TO PLAY" : status_});
    }
}

// Two small lines about the agent: a light (amber working, green waiting on you), what it's doing, model, context.
void Game::AgentLines(Hud& hud, float x, float y, int align) const {
    if (!opt_.agentPanel) return;
    const AgentStatus& a = agent_.Status();
    if (!a.present) return;
    const Map& m = CurrentMap();
    const bool light = Luma(m.pal.fog) > 200 && !(paused_ && mode_ == Mode::Play);
    const Rgb ink = light ? MakeRgb(70, 70, 76) : MakeRgb(236, 234, 240);
    const Rgb dim = light ? MakeRgb(130, 130, 138) : MakeRgb(176, 172, 190);
    int secs = static_cast<int>(a.since);
    char clock[16];
    std::snprintf(clock, sizeof clock, "%d:%02d", secs / 60, secs % 60);
    std::string what = a.working ? a.activity + " " + clock : "YOUR TURN";
    const bool pulse = std::fmod(time_, 1.2) < 0.8;
    Rgb dot = a.working ? (pulse ? MakeRgb(255, 176, 48) : MakeRgb(150, 100, 30)) : MakeRgb(80, 220, 120);
    if (m.pal.mono) dot = a.working ? (pulse ? MakeRgb(40, 40, 40) : MakeRgb(150, 150, 150)) : MakeRgb(40, 40, 40);
    float tx = align < 0 ? x + 0.03f : x;
    hud.dots.push_back({align < 0 ? x + 0.008f : x - 0.02f, y, dot});
    hud.texts.push_back({tx, y, align, 1, ink, "CLAUDE  " + what});
    std::string sub = a.model;
    if (a.contextK > 0) sub += (sub.empty() ? "" : "  ") + std::to_string(a.contextK) + "K CTX";
    if (!sub.empty()) hud.texts.push_back({tx, y + 0.04f, align, 1, dim, sub});
}

void Game::BuildHud(Hud& hud) const {
    hud = Hud{};
    const auto& maps = Maps();
    if (mode_ == Mode::Menu) {
        // Minimal: the logo, the map names, your best on the one picked, one hint.
        hud.dim = 0.35f;
        hud.logo = true;
        hud.logoY = 0.24f;
        hud.mono = CurrentMap().pal.mono;
        const Rgb faint = MakeRgb(150, 146, 166);
        float y = 0.42f;
        for (size_t i = 0; i < maps.size(); ++i) {
            bool sel = static_cast<int>(i) == menuSel_;
            hud.texts.push_back({0.5f, y, 0, 1, sel ? kWhite : faint, sel ? "> " + maps[i].title + " <" : maps[i].title});
            y += 0.055f;
        }
        double best = best_[static_cast<size_t>(menuSel_)];
        if (best >= 0) hud.texts.push_back({0.5f, y + 0.02f, 0, 1, kGold, FormatTime(best, false)});
        hud.texts.push_back({0.5f, 0.86f, 0, 1, faint, "ENTER"});
        AgentLines(hud, 0.05f, 0.93f, -1);
        return;
    }

    const Map& m = CurrentMap();
    if (!fullHud_) {
        BuildCleanHud(hud);
        return;
    }
    hud.crosshair = true;

    // Timer and best.
    Rgb timeColor = run_ == Run::Ready ? kDim : (run_ == Run::Done ? kGold : kWhite);
    hud.texts.push_back({0.5f, 0.1f, 0, 2, timeColor, FormatTime(runTime_, false)});
    double best = best_[static_cast<size_t>(map_)];
    hud.texts.push_back({0.5f, 0.165f, 0, 1, kDim, best >= 0 ? "PB " + FormatTime(best, false) : "NO PB YET"});

    // Map, checkpoint.
    int cpTotal = 0;
    for (const Zone& z : m.zones) cpTotal += z.kind == ZoneKind::Checkpoint ? 1 : 0;
    hud.texts.push_back({0.95f - 0.025f, 0.1f, 1, 1, kDim, m.title + "  CP " + std::to_string(checkpointsHit_) + "/" + std::to_string(cpTotal)});

    // Speed.
    float speed = Speed();
    hud.speedFrac = speed / 2000.0f;
    hud.accent = SpeedColor();
    hud.texts.push_back({0.5f, 0.795f, 0, 2, SpeedColor(), std::to_string(static_cast<int>(speed))});

    // Item, bottom left; hints, bottom right.
    hud.texts.push_back({0.05f + 0.025f, 0.88f, -1, 1, kDim, ItemName(item_, finish_)});
    if (run_ != Run::Running) hud.texts.push_back({0.95f - 0.025f, 0.88f, 1, 1, kDim, "Q ITEM  F INSPECT  R RESTART"});
    if (run_ == Run::Ready && inStart_) {
        bool bhop = m.id.rfind("bhop", 0) == 0;
        hud.texts.push_back({0.5f, 0.63f, 0, 1, kWhite,
                             bhop ? "HOLD SPACE. STRAFE AND TURN THE SAME WAY." : "HOLD A OR D INTO THE RAMP. NEVER W."});
    }
    if (run_ == Run::Done) hud.texts.push_back({0.5f, 0.63f, 0, 1, kWhite, "R TO GO AGAIN"});

    if (time_ < msgUntil_) {
        hud.texts.push_back({0.5f, 0.36f, 0, 2, msgColor_, msgA_});
        if (!msgB_.empty()) hud.texts.push_back({0.5f, 0.43f, 0, 1, kWhite, msgB_});
    }
    if (paused_) {
        hud.dim = 0.4f;
        hud.texts.push_back({0.5f, 0.5f, 0, 2, kWhite, "PAUSED"});
        hud.texts.push_back({0.5f, 0.57f, 0, 1, kDim, status_.empty() ? "CLICK TO PLAY" : status_});
    }
    AgentLines(hud, 0.05f + 0.025f, 0.8f, -1);
}

// ---------------------------------------------------------------- save data

void Game::LoadSave() {
    if (opt_.dataDir.empty()) return;
    const auto& maps = Maps();
    std::ifstream f(std::filesystem::path(opt_.dataDir) / "best.txt");
    std::string id;
    double t;
    while (f >> id >> t) {
        for (size_t i = 0; i < maps.size(); ++i) {
            if (maps[i].id == id && t > 0) best_[i] = t;
        }
    }
    for (size_t i = 0; i < maps.size(); ++i) {
        LoadGhost((std::filesystem::path(opt_.dataDir) / ("ghost_" + maps[i].id + ".clip")).string(), ghosts_[i]);
    }
}

void Game::SaveBest() const {
    if (opt_.dataDir.empty()) return;
    std::error_code ec;
    std::filesystem::create_directories(opt_.dataDir, ec);
    std::ofstream f(std::filesystem::path(opt_.dataDir) / "best.txt");
    const auto& maps = Maps();
    for (size_t i = 0; i < maps.size(); ++i) {
        if (best_[i] > 0) f << maps[i].id << ' ' << best_[i] << '\n';
    }
}

bool Game::SaveGhost(const std::vector<GhostFrame>& frames, double time, const std::string& path) const {
    std::ofstream f(path);
    if (!f) return false;
    f << "SURFCLIP 1\nmap " << CurrentMap().id << "\ntime " << time << "\nrate " << kGhostRate << "\n";
    for (const GhostFrame& c : frames) f << c.pos.x << ' ' << c.pos.y << ' ' << c.pos.z << ' ' << c.yaw << ' ' << c.pitch << '\n';
    return static_cast<bool>(f);
}

bool Game::LoadGhost(const std::string& path, std::vector<GhostFrame>& frames) const {
    std::ifstream f(path);
    if (!f) return false;
    std::string line;
    frames.clear();
    while (std::getline(f, line)) {
        if (line.empty() || std::isalpha(static_cast<unsigned char>(line[0]))) continue;
        std::istringstream ss(line);
        GhostFrame c;
        if (ss >> c.pos.x >> c.pos.y >> c.pos.z >> c.yaw >> c.pitch) frames.push_back(c);
    }
    return !frames.empty();
}

}  // namespace surf
