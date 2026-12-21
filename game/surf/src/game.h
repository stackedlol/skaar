// This file is part of Skaar. GPLv2 or later.
// SURF game state: menu, runs, best times and ghosts, held items, HUD.
#pragma once

#include <string>
#include <vector>

#include "agent.h"
#include "bot.h"
#include "move.h"
#include "render.h"

namespace surf {

enum Hold : int { kForward, kBack, kLeft, kRight, kJump, kTurnLeft, kTurnRight, kLookUp, kLookDown, kHoldCount };

// One frame of input. Frontends fill it from keys and mouse.
struct Input {
    bool hold[kHoldCount] = {};
    float yaw = 0;    // radians to turn this frame, + = left
    float pitch = 0;  // radians, + = up
    // Presses this frame.
    bool restart = false, nextItem = false, inspect = false;
    bool back = false;     // Esc: to the menu, or quit from the menu
    bool confirm = false;  // Enter / Space in the menu
    bool up = false, down = false;
    int pick = -1;         // a number key in the menu
    bool hudStyle = false; // H: minimal HUD <-> full HUD
};

struct Options {
    float turnSpeed = 160 * kDeg;  // keyboard turning, radians per second
    float fov = 90;                // horizontal at 4:3, Source style
    int startMap = -1;             // -1 opens the menu
    bool autopilot = false;        // demo: the bot plays and loops
    bool fullHud = false;          // start with the full HUD instead of the minimal one
    bool agentPanel = false;       // show what the coding agent next to you is doing (reads its local log)
    bool hints = true;             // the controls line on the first run
    std::string dataDir;           // best times and ghosts; empty = don't save
};

struct GhostFrame {
    Vec3 pos;
    float yaw = 0, pitch = 0;
};

class Game {
public:
    static constexpr double kTick = 1.0 / 128.0;
    static constexpr int kGhostRate = 64;

    explicit Game(const Options& opt);
    void Update(double dt, const Input& in);
    void View(SceneView& sv) const;
    void BuildHud(Hud& hud) const;
    const Map& CurrentMap() const;
    bool Quit() const { return quit_; }
    bool InMenu() const { return mode_ == Mode::Menu; }
    bool Demo() const { return opt_.autopilot; }
    void Pause(bool paused) { paused_ = paused; }
    bool Paused() const { return paused_; }
    void Click();  // a click (not a drag) on the window: play from the menu
    void SetStatus(std::string s) { status_ = std::move(s); }  // a frontend line, e.g. input mode
    void SetItem(ItemKind k) { item_ = k; itemT_ = 1; inspectT_ = -1; }
    void SetFinish(Finish f) { finish_ = f; }
    void SetInspect(double t) { inspectT_ = t; }
    double Best(int map) const { return best_[static_cast<size_t>(map)]; }
    bool HasGhost(int map) const { return ghosts_[static_cast<size_t>(map)].size() > 1; }
    bool RunDone() const { return run_ == Run::Done; }

private:
    enum class Mode { Menu, Play };
    enum class Run { Ready, Running, Done };

    void StartMap(int index);
    void Restart();
    void Respawn(int spawn);
    void Tick(const Input& in);
    void FinishRun();
    void Autopilot(MoveInput& mi);
    void BuildCleanHud(Hud& hud) const;
    void AgentLines(Hud& hud, float x, float y, int align) const;
    MoveParams Params(const Map& m) const;
    void NextItem(bool random);
    void Message(std::string a, std::string b, Rgb color, double seconds = 3.0);
    void LoadSave();
    void SaveBest() const;
    bool SaveGhost(const std::vector<GhostFrame>& frames, double time, const std::string& path) const;
    bool LoadGhost(const std::string& path, std::vector<GhostFrame>& frames) const;
    float Speed() const;
    Rgb SpeedColor() const;

    Options opt_;
    Mode mode_ = Mode::Menu;
    bool quit_ = false;
    bool paused_ = false;
    int menuSel_ = 0;
    int map_ = 0;
    double time_ = 0;
    double accum_ = 0;

    Player pl_, prev_;
    float yaw_ = 0, pitch_ = 0, roll_ = 0;
    float yawRate_ = 0;

    Run run_ = Run::Ready;
    double runTime_ = 0;
    double doneAt_ = 0;
    BotState bot_;
    bool inStart_ = false;
    int checkpoint_ = 0;
    int checkpointsHit_ = 0;
    float maxSpeed_ = 0;

    bool fullHud_ = false;
    int tickCount_ = 0;
    std::vector<GhostFrame> trail_;  // this run's line; a new best turns it into the ghost
    std::vector<std::vector<GhostFrame>> ghosts_;
    std::vector<double> best_;

    ItemKind item_ = ItemKind::Balisong;
    Finish finish_ = Finish::Fade;
    double itemT_ = 0;      // time since the item came up
    double inspectT_ = -1;  // time since inspect started
    uint32_t rng_ = 0x5eed1234u;

    float bobPhase_ = 0;
    float swayYaw_ = 0, swayPitch_ = 0;
    float lean_ = 0;      // viewmodel tilt into the strafe key
    float moveSide_ = 0;  // last tick's strafe input (player or bot)
    float landDip_ = 0;
    float fovBoost_ = 0;  // degrees added at speed
    bool shownControls_ = false;

    AgentWatch agent_;

    std::string msgA_, msgB_;
    Rgb msgColor_ = MakeRgb(255, 255, 255);
    double msgUntil_ = 0;
    std::string status_;
};

std::string FormatTime(double seconds, bool millis);

}  // namespace surf
