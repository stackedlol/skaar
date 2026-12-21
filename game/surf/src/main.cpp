// This file is part of Skaar. GPLv2 or later.
// SURF: a surf / bhop micro-game for the terminal and a floating window.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "agent.h"
#include "frontends.h"
#include "bot.h"
#include "game.h"
#include "maps.h"
#include "move.h"
#include "render.h"

using namespace surf;

#ifdef _WIN32
// Two kernel32 calls, declared here rather than pulling <windows.h> (and its min/max/near/far macros) into the game.
extern "C" __declspec(dllimport) unsigned long __stdcall GetConsoleProcessList(unsigned long* list, unsigned long count);
extern "C" __declspec(dllimport) int __stdcall FreeConsole(void);
#endif

namespace {

const char* kUsage =
    "usage: surf [options]\n"
    "  (no option)        play in this terminal (kitty graphics if available, else half-blocks)\n"
    "  --window           play in a small always-on-top window (needs SDL2)\n"
    "  --map 1            skip the menu and start the map\n"
    "  --hud full         start with the full HUD (H switches in game)\n"
    "  --sens S           mouse sensitivity, Source scale (window; default 2.0)\n"
    "  --term-sens S      terminal mouse turn multiplier (default 1.0)\n"
    "  --fov F            horizontal FOV at 4:3 (default 90)\n"
    "  --turn DEG         keyboard turn speed in degrees per second (default 160)\n"
    "  --demo             watch the bot play (map 1 unless --map)\n"
    "  --halfblock        terminal: draw with half-block characters even in kitty\n"
    "  --no-dither        turn off ordered dithering\n"
    "  --size WxH         window size (default 400x460)\n"
    "  --scale N          window: screen pixels per game pixel (default 2)\n"
    "  --opacity A        window opacity 0.2-1.0 (default 1.0)\n"
    "  --selftest         run the movement checks and exit\n"
    "  --shot FILE.ppm    render one frame to a PPM image and exit\n"
    "      [--pos X Y Z] [--yaw D] [--pitch D] [--item 0-15] [--finish 0-16] [--inspect T] [--res WxH] [--menu] [--no-hud]\n";

std::string DataDir() {
    if (const char* e = std::getenv("SURF_HOME")) return e;
#ifdef _WIN32
    if (const char* l = std::getenv("LOCALAPPDATA")) return std::string(l) + "\\skaar-surf";
#endif
    if (const char* x = std::getenv("XDG_DATA_HOME")) return std::string(x) + "/skaar-surf";
    if (const char* h = std::getenv("HOME")) return std::string(h) + "/.local/share/skaar-surf";
    return "";
}

bool WritePpm(const std::string& path, const Framebuffer& fb) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    std::fprintf(f, "P6\n%d %d\n255\n", fb.w, fb.h);
    for (Rgb c : fb.color) {
        unsigned char px[3] = {static_cast<unsigned char>(R(c)), static_cast<unsigned char>(G(c)), static_cast<unsigned char>(B(c))};
        std::fwrite(px, 1, 3, f);
    }
    std::fclose(f);
    return true;
}

// ---------------------------------------------------------------- self test

int failures = 0;
void Check(bool ok, const char* what, const std::string& detail) {
    std::printf("  %s  %-46s %s\n", ok ? "ok  " : "FAIL", what, detail.c_str());
    if (!ok) ++failures;
}

std::string Fmt(const char* f, double a, double b = 0, double c = 0) {
    char buf[128];
    std::snprintf(buf, sizeof buf, f, a, b, c);
    return buf;
}

int SelfTest() {
    std::printf("surf selftest\n");
    const Map& haze = Maps()[0];  // MONO: the overpass, with the start deck and first ramp the checks below stand on
    MoveParams mp;
    const float dt = 1.0f / 128.0f;

    {  // Standing on the start deck: no sinking, no drifting.
        Player p;
        p.origin = haze.spawns[0].pos;
        MoveInput in;
        for (int i = 0; i < 256; ++i) PlayerMove(haze, mp, in, dt, p);
        Check(p.onGround && std::fabs(p.origin.z - 2048) < 1.0f, "stand on the start deck for 2 s", Fmt("z=%.2f ground=%.0f", p.origin.z, p.onGround));
    }
    {  // Walking reaches max speed and friction stops you.
        Player p;
        p.origin = haze.spawns[0].pos;
        MoveInput in;
        in.forward = 1;
        for (int i = 0; i < 64; ++i) PlayerMove(haze, mp, in, dt, p);
        float run = Length2D(p.velocity);
        in.forward = 0;
        for (int i = 0; i < 128; ++i) PlayerMove(haze, mp, in, dt, p);
        Check(std::fabs(run - 250) < 5 && Length2D(p.velocity) < 1, "walk to 250 ups, friction to a stop", Fmt("run=%.1f stop=%.2f", run, Length2D(p.velocity)));
    }
    {  // Walls stop you.
        Player p;
        p.origin = {-300, 0, 2049};
        MoveInput in;
        in.forward = 1;
        in.yaw = kPi;
        for (int i = 0; i < 256; ++i) PlayerMove(haze, mp, in, dt, p);
        Check(p.origin.x > -400 + 16 - 0.5f && p.origin.x < -360, "walk into the back wall, stop at it", Fmt("x=%.2f", p.origin.x));
    }
    {  // A jump is 57 units high.
        Player p;
        p.origin = haze.spawns[0].pos;
        MoveInput in;
        in.jump = true;
        float top = p.origin.z;
        PlayerMove(haze, mp, in, dt, p);
        in.jump = false;
        for (int i = 0; i < 200; ++i) {
            PlayerMove(haze, mp, in, dt, p);
            top = std::max(top, p.origin.z);
        }
        Check(std::fabs(top - 2048 - 57) < 2.5f && p.onGround, "jump apex 57 units, land again", Fmt("apex=%.2f", top - 2048));
    }
    {  // Surf: drop onto the first ramp, hold the strafe key into it, aim a little down the slope.
        Player p;
        p.origin = {400, 0, 1700};
        p.velocity = {300, 0, 0};
        MoveInput in;
        in.side = 1;  // the ridge is at y=-300, to the right when facing +X
        in.yaw = 0.12f;
        int surfTicks = 0, ticks = 0;
        float peak = 0;
        while (ticks < 128 * 6 && p.origin.x < 3050 && p.origin.z > 0) {
            PlayerMove(haze, mp, in, dt, p);
            surfTicks += p.surfing ? 1 : 0;
            peak = std::max(peak, Length2D(p.velocity));
            ++ticks;
        }
        Check(p.origin.x > 3000 && p.origin.z > 500, "surf ramp 1 to its end without falling off",
              Fmt("x=%.0f z=%.0f t=%.2fs", p.origin.x, p.origin.z, ticks / 128.0));
        Check(surfTicks > ticks * 6 / 10, "on the ramp most of the way", Fmt("%.0f%% of ticks", 100.0 * surfTicks / std::max(1, ticks)));
        Check(peak > 900, "the ramp turns the fall into speed", Fmt("peak %.0f ups", peak));
    }
    {  // Not holding into the ramp slides you off the bottom edge.
        Player p;
        p.origin = {400, 0, 1700};
        p.velocity = {300, 0, 0};
        MoveInput in;
        for (int i = 0; i < 128 * 4; ++i) PlayerMove(haze, mp, in, dt, p);
        Check(p.origin.y > 180 && !p.surfing, "no strafe input: you slide off the bottom", Fmt("y=%.0f z=%.0f", p.origin.y, p.origin.z));
    }
    {  // A simple bot finishes every surf map: walk off the start, then on each ramp hold the key the HUD hint shows
       // and aim a little down the slope. If it can, a person can.
        for (const Map& m : Maps()) {
            if (m.ramps.empty()) continue;
            const MoveParams bp = ParamsFor(m);
            Player p;
            p.origin = m.spawns[0].pos;
            BotState bot;
            bool finished = false;
            int ticks = 0;
            float peak = 0;
            while (ticks < 128 * 60 && !finished && p.origin.z > m.killZ) {
                MoveInput in;
                BotThink(m, bp, p, bot, in);
                PlayerMove(m, bp, in, dt, p);
                peak = std::max(peak, Length2D(p.velocity));
                for (const Zone& z : m.zones) {
                    Vec3 mn = p.origin + Player::kMins, mx = p.origin + Player::kMaxs;
                    bool in3 = mx.x > z.mins.x && mn.x < z.maxs.x && mx.y > z.mins.y && mn.y < z.maxs.y && mx.z > z.mins.z && mn.z < z.maxs.z;
                    if (in3 && z.kind == ZoneKind::End) finished = true;
                }
                ++ticks;
            }
            Check(finished, ("bot finishes " + m.id).c_str(),
                  Fmt("t=%.1fs peak=%.0f ups, last at x=%.0f", ticks / 128.0, peak, p.origin.x));
        }
    }
    {  // Bhop: auto-hop while strafing and turning gains speed; just holding forward doesn't.
        Map flat;
        MapBuilder b(flat);
        int mat = b.Mat({});
        b.Box({-50000, -50000, -64}, {50000, 50000, 0}, mat);
        auto run = [&](bool strafe) {
            Player p;
            p.origin = {0, 0, 0.5f};
            p.velocity = {250, 0, 0};
            MoveInput in;
            in.jump = true;
            float yaw = 0;
            for (int i = 0; i < 128 * 6; ++i) {
                if (strafe) {
                    in.side = 1;
                    in.forward = 0;
                    yaw -= 150 * kDeg * dt;
                } else {
                    in.forward = 1;
                }
                in.yaw = yaw;
                PlayerMove(flat, mp, in, dt, p);
            }
            return Length2D(p.velocity);
        };
        float strafed = run(true), plain = run(false);
        Check(strafed > 500, "auto-hop + strafe + turn gains speed", Fmt("%.0f ups after 6 s", strafed));
        Check(plain < 300, "auto-hop holding W stays near 250", Fmt("%.0f ups", plain));
    }
    {  // The bot clears the bhop map: run up, hop, strafe for speed, steer each landing onto the next block.
        for (const Map& m : Maps()) {
            if (m.route.empty()) continue;
            const MoveParams bp = ParamsFor(m);
            Player p;
            p.origin = m.spawns[0].pos;
            BotState bot;
            bool finished = false;
            int ticks = 0;
            float peak = 0;
            while (ticks < 128 * 90 && !finished && p.origin.z > m.killZ) {
                MoveInput in;
                BotThink(m, bp, p, bot, in);
                PlayerMove(m, bp, in, dt, p);
                peak = std::max(peak, Length2D(p.velocity));
                for (const Zone& z : m.zones) {
                    Vec3 mn = p.origin + Player::kMins, mx = p.origin + Player::kMaxs;
                    if (z.kind == ZoneKind::End && mx.x > z.mins.x && mn.x < z.maxs.x && mx.y > z.mins.y && mn.y < z.maxs.y &&
                        mx.z > z.mins.z && mn.z < z.maxs.z) {
                        finished = true;
                    }
                }
                ++ticks;
            }
            Check(finished, ("bot hops through " + m.id).c_str(),
                  Fmt("t=%.1fs peak=%.0f ups, last at x=%.0f", ticks / 128.0, peak, p.origin.x) +
                      " (stop " + std::to_string(bot.from) + "/" + std::to_string(m.route.size() - 1) + ")");
        }
    }
    {  // Every map: spawns are not inside brushes, and there is a start and an end.
        for (const Map& m : Maps()) {
            bool ok = true;
            for (const Spawn& s : m.spawns) ok = ok && !m.TraceBox(s.pos, s.pos, Player::kMins, Player::kMaxs).startSolid;
            bool start = false, end = false;
            for (const Zone& z : m.zones) {
                start = start || z.kind == ZoneKind::Start;
                end = end || z.kind == ZoneKind::End;
            }
            Check(ok && start && end, ("map " + m.id + ": spawns clear, start and end zones").c_str(),
                  Fmt("%.0f brushes, %.0f spawns", static_cast<double>(m.brushes.size()), static_cast<double>(m.spawns.size())));
        }
    }
    {  // The game layer end to end: an autopilot run finishes, saves a PB and its ghost, and both reload.
        namespace fs = std::filesystem;
        fs::path dir = fs::temp_directory_path() / ("surf-selftest-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        fs::remove_all(dir);
        Options o;
        o.dataDir = dir.string();
        o.startMap = 0;
        o.autopilot = true;
        bool done = false;
        double best = -1;
        {
            Game g(o);
            Input none;
            for (int i = 0; i < 60 * 90 && !g.RunDone(); ++i) g.Update(1.0 / 60.0, none);
            done = g.RunDone();
            best = g.Best(0);
        }
        Options o2 = o;
        o2.autopilot = false;
        Game g2(o2);
        bool files = fs::exists(dir / "best.txt") && fs::exists(dir / ("ghost_" + Maps()[0].id + ".clip"));
        Check(done && best > 0, "game: a run finishes and counts", Fmt("time %.3f s", best));
        Check(files && g2.Best(0) == g2.Best(0) && g2.Best(0) > 0 && g2.HasGhost(0), "game: PB and ghost load back", dir.string());
        fs::remove_all(dir);
    }
    {  // Every held item has its own name and shows up on screen: in hand, at the peak of its inspect, and after it.
        bool ok = true;
        std::string bad;
        std::vector<std::string> names;
        Framebuffer fb;
        fb.Resize(160, 120);
        for (int i = 0; i < static_cast<int>(ItemKind::Count); ++i) {
            const ItemKind k = static_cast<ItemKind>(i);
            const std::string name = ItemName(k, Finish::Fade);
            bool good = std::find(names.begin(), names.end(), name) == names.end();
            names.push_back(name);
            for (float insp : {-1.0f, 0.34f, 0.9f}) {
                SceneView sv;
                sv.cam.pos = haze.spawns[0].pos;
                sv.vm.item = k;
                sv.vm.inspect = insp;
                RenderScene(haze, sv, fb);
                good = good && std::count(fb.mask.begin(), fb.mask.end(), uint8_t{1}) > 300;
            }
            if (!good) bad += " " + name;
            ok = ok && good;
        }
        Check(ok, "items: each has a name and is drawn", ok ? std::to_string(names.size()) + " items" : "bad:" + bad);
    }
    {  // The agent panel reads a Claude Code log: a tool call means working, an end_turn means it's your turn.
        const std::string ts = "\"timestamp\":\"2026-01-01T00:00:10.000Z\"";
        std::string tail =
            "{\"type\":\"user\",\"message\":{\"role\":\"user\",\"content\":\"go\"}," + ts + "}\n"
            "{\"type\":\"assistant\",\"message\":{\"role\":\"assistant\",\"model\":\"claude-opus-5-5\",\"stop_reason\":\"tool_use\","
            "\"content\":[{\"type\":\"tool_use\",\"name\":\"Bash\",\"input\":{\"command\":\"ls \\\"x\\\"\"}}],"
            "\"usage\":{\"input_tokens\":10,\"cache_read_input_tokens\":120000,\"cache_creation_input_tokens\":2000}}," + ts + "}\n"
            "{\"type\":\"api-request\",\"x\":1}\n";
        AgentStatus a = AgentWatch::ParseTail(tail, 0);
        Check(a.present && a.working && a.activity == "BASH" && a.model == "OPUS 5.5" && a.contextK == 122,
              "agent panel: a tool call reads as working", a.activity + " / " + a.model + " / " + std::to_string(a.contextK) + "K");
        tail += "{\"type\":\"assistant\",\"message\":{\"role\":\"assistant\",\"model\":\"claude-opus-5-5\",\"stop_reason\":\"end_turn\","
                "\"content\":[{\"type\":\"text\",\"text\":\"done\"}]}," + ts + "}\n";
        AgentStatus b = AgentWatch::ParseTail(tail, 0);
        Check(b.present && !b.working, "agent panel: end of turn reads as your turn", b.working ? "working" : "idle");
    }
    {  // MONO: the one map, in greys, with banked ramps whose pieces join without a gap.
        const Map& mono = Maps()[0];
        bool grey = mono.pal.mono;
        for (const Material& mat : mono.mats) grey = grey && R(mat.color) == G(mat.color) && G(mat.color) == B(mat.color);
        Check(Maps().size() == 1 && grey, ("map " + mono.id + ": the only map, in greys").c_str(), mono.title);
        float worst = 0, turn = 0;
        for (size_t i = 1; i < mono.ramps.size(); ++i) {
            const RampInfo &a = mono.ramps[i - 1], &b = mono.ramps[i];
            if (Length(b.a - a.b) > 1) continue;  // a new ramp, not the next piece of this one
            worst = std::max(worst, Length(b.a - a.b));
            turn += std::fabs(std::remainder(std::atan2(b.b.y - b.a.y, b.b.x - b.a.x) - std::atan2(a.b.y - a.a.y, a.b.x - a.a.x), 2 * kPi));
        }
        Check(mono.ramps.size() > 7 && turn > 4.0f && worst < 0.01f, ("map " + mono.id + ": seven ramps, banked into bends").c_str(),
              Fmt("%.0f pieces, %.1f rad of bends", static_cast<double>(mono.ramps.size()), turn));
    }
    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}

}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    // Opened from Explorer or the Start menu, Windows gives surf a console of its own. The game is the window, so
    // let the console go. From a terminal the console is shared (the shell is on it too) and stays.
    unsigned long procs[2];
    if (argc == 1 && GetConsoleProcessList(procs, 2) == 1) FreeConsole();
#endif
    Options opt;
    FrontOptions fo;
    opt.dataDir = DataDir();
    bool window = false, selftest = false, menuShot = false;
    std::string shot;
    bool havePos = false, haveYaw = false, havePitch = false, noHud = false;
    Vec3 pos;
    float yaw = 0, pitch = 0, inspect = -1;
    int item = -1, resW = 480, resH = 270, finish = -1;
    double shotTime = 0;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() -> const char* {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "surf: %s needs a value\n", a.c_str());
                std::exit(2);
            }
            return argv[++i];
        };
        if (a == "--window" || a == "--float" || a == "window" || a == "float") window = true;
        else if (a == "--map") opt.startMap = std::atoi(next()) - 1;
        else if (a == "--sens") fo.sens = static_cast<float>(std::atof(next()));
        else if (a == "--term-sens") fo.termMouseSens = static_cast<float>(std::atof(next()));
        else if (a == "--fov") opt.fov = static_cast<float>(std::atof(next()));
        else if (a == "--turn") opt.turnSpeed = static_cast<float>(std::atof(next())) * kDeg;
        else if (a == "--demo" || a == "demo") opt.autopilot = true;
        else if (a == "--hud") opt.fullHud = std::string(next()) == "full";
        else if (a == "--halfblock") fo.halfBlock = true;
        else if (a == "--no-dither") fo.dither = false;
        else if (a == "--size") std::sscanf(next(), "%dx%d", &fo.width, &fo.height);
        else if (a == "--scale") fo.pixelScale = std::max(1, std::atoi(next()));
        else if (a == "--opacity") fo.opacity = Clamp(static_cast<float>(std::atof(next())), 0.2f, 1.0f);
        else if (a == "--frames") fo.frames = std::atoi(next());
        else if (a == "--selftest") selftest = true;
        else if (a == "--has-window") return WindowAvailable() ? 0 : 1;
        else if (a == "--shot") shot = next();
        else if (a == "--pos") {
            pos.x = static_cast<float>(std::atof(next()));
            pos.y = static_cast<float>(std::atof(next()));
            pos.z = static_cast<float>(std::atof(next()));
            havePos = true;
        } else if (a == "--yaw") { yaw = static_cast<float>(std::atof(next())) * kDeg; haveYaw = true; }
        else if (a == "--pitch") { pitch = static_cast<float>(std::atof(next())) * kDeg; havePitch = true; }
        else if (a == "--item") item = std::atoi(next());
        else if (a == "--finish") finish = std::atoi(next());
        else if (a == "--inspect") inspect = static_cast<float>(std::atof(next()));
        else if (a == "--agent") opt.agentPanel = true;
        else if (a == "--res") std::sscanf(next(), "%dx%d", &resW, &resH);
        else if (a == "--menu") menuShot = true;
        else if (a == "--no-hud") noHud = true;
        else if (a == "--time") shotTime = std::atof(next());
        else if (a == "-h" || a == "--help" || a == "help") {
            std::fputs(kUsage, stdout);
            return 0;
        } else {
            std::fprintf(stderr, "surf: unknown option %s\n%s", a.c_str(), kUsage);
            return 2;
        }
    }

    if (selftest) return SelfTest();

    if (!shot.empty()) {
        opt.dataDir.clear();
        opt.hints = false;
        if (!menuShot && opt.startMap < 0) opt.startMap = 0;
        Game game(opt);
        game.SetItem(static_cast<ItemKind>(std::max(0, item) % static_cast<int>(ItemKind::Count)));
        if (finish >= 0) game.SetFinish(static_cast<Finish>(finish % static_cast<int>(Finish::Count)));
        Input none;
        for (int i = 0; i < std::max(8, static_cast<int>(shotTime * 60)); ++i) game.Update(1.0 / 60, none);
        if (item >= 0 || shotTime == 0) game.SetItem(static_cast<ItemKind>(std::max(0, item) % static_cast<int>(ItemKind::Count)));
        if (inspect >= 0) game.SetInspect(inspect);
        SceneView sv;
        game.View(sv);
        if (havePos) sv.cam.pos = pos;
        if (haveYaw) sv.cam.yaw = yaw;
        if (havePitch) sv.cam.pitch = pitch;
        Framebuffer fb;
        fb.Resize(resW, resH);
        RenderScene(game.CurrentMap(), sv, fb);
        if (!noHud) {
            Hud hud;
            game.BuildHud(hud);
            DrawHud(hud, fb, true);
        }
        PostProcess(fb, fo.dither);
        if (!WritePpm(shot, fb)) {
            std::fprintf(stderr, "surf: can't write %s\n", shot.c_str());
            return 1;
        }
        return 0;
    }

    opt.agentPanel = true;  // interactive: show the agent next to you
    if (opt.autopilot) {
        if (opt.startMap < 0) opt.startMap = 0;
        opt.dataDir.clear();  // demo runs don't touch your times
    }
    Game game(opt);
    if (window) {
        if (!WindowAvailable()) {
            std::fprintf(stderr, "surf: this build has no window support (SDL2 wasn't found). Run `surf` to play in the terminal.\n");
            return 1;
        }
        return RunWindow(game, fo);
    }
    return RunTerminal(game, fo);
}
