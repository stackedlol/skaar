// This file is part of Skaar. GPLv2 or later.
// SURF software renderer: fogged low-poly world, ghost, held item viewmodel, pixel HUD and a 5x7 font.
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "world.h"

namespace surf {

// What's in your hand: a knife, or something from the smoke shop. All modelled here from generic types, with generic
// names; no game's models or skins, and no real brands.
enum class ItemKind : uint8_t {
    Balisong, Karambit, Bayonet, Flip, Gut, Bowie, Falchion, Stiletto,
    Talon, Skeleton, Navaja, Kukri, Tanto, PushDagger,
    PouchTin, BoxMod, PodVape, ERig, Bong, FlipLighter, GlassPipe,
    Count
};
// Finishes, picked at random each time an item comes up; glass takes them as a tint. Drawn by us; generic names.
enum class Finish : uint8_t {
    Fade, Nebula, Damascus, CaseHardened, Spiderweb, TigerStripe, Blackout, Sapphire, Marble,
    Chrome, Gold, OilSlick, Emerald, Ruby, Lava, Carbon, Arctic,
    Count
};

struct Framebuffer {
    int w = 0, h = 0;
    std::vector<Rgb> color;
    std::vector<float> depth;     // 1/z, larger is nearer; 0 = nothing drawn
    std::vector<uint8_t> mask;    // viewmodel coverage, for the outline
    void Resize(int width, int height);
};

struct Camera {
    Vec3 pos;
    float yaw = 0, pitch = 0, roll = 0;  // radians; pitch up is positive
    float vfov = 73.74f * kDeg;          // vertical field of view
};

struct ViewmodelPose {
    ItemKind item = ItemKind::Balisong;
    Finish finish = Finish::Fade;
    Vec3 offset;          // extra view-space offset (bob, dip)
    float swayYaw = 0;    // radians, lag from turning
    float swayPitch = 0;
    float roll = 0;
    float raise = 1;      // 0 = lowered off screen, 1 = in hand
    float drawn = 1;      // seconds since it came up (folding knives and the lighter flick open once the hand is up)
    float inspect = -1;   // 0..1 while inspecting, else < 0
    float time = 0;
    float glint = 0;      // 0..1: a star of light on the blade tip
};

struct SceneView {
    Camera cam;
    float time = 0;
    bool ghost = false;
    Vec3 ghostOrigin;
    float ghostYaw = 0;
    bool viewmodel = true;
    ViewmodelPose vm;
    Vec3 velocity;        // for the speed lines
    float speedFx = 0;    // 0..1: how strongly to draw them
};

struct HudText {
    float x = 0, y = 0;  // 0..1 of the screen
    int align = 0;       // -1 left, 0 center, 1 right
    int size = 1;        // 1 normal, 2 large
    Rgb color = MakeRgb(255, 255, 255);
    std::string text;
};

struct HudDot {
    float x = 0, y = 0;  // 0..1 of the screen
    Rgb color = MakeRgb(255, 255, 255);
};

struct Hud {
    std::vector<HudText> texts;
    std::vector<HudDot> dots;  // small round status lights
    bool crosshair = false;
    float speedFrac = -1;      // < 0 hides the speed bar
    Rgb accent = MakeRgb(255, 255, 255);
    float dim = 0;             // darken the scene (menus), 0..1
    bool logo = false;         // the big SURF title
    float logoY = 0.22f;
    bool clean = false;        // minimal HUD: a small dot for a crosshair
    bool lightBg = false;      // bright map: dark text with a light shadow
    bool mono = false;         // black and white map: grey logo
};

// Draw the world, ghost and viewmodel into fb (fb must be sized).
void RenderScene(const Map& map, const SceneView& view, Framebuffer& fb);

// Pixel HUD: crosshair, speed bar, logo. Text too unless textAsPixels is false
// (the half-block terminal draws text with real characters instead).
void DrawHud(const Hud& hud, Framebuffer& fb, bool textAsPixels);

// Ordered dithering to a reduced palette.
void PostProcess(Framebuffer& fb, bool dither);

int HudTextScale(const Framebuffer& fb, int size);
void DrawText(Framebuffer& fb, int x, int y, std::string_view s, Rgb color, int scale, bool shadow,
              Rgb shadowColor = MakeRgb(10, 8, 18));
int TextWidth(std::string_view s, int scale);

std::string ItemName(ItemKind k, Finish f);

}  // namespace surf
