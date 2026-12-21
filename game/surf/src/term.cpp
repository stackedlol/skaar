// This file is part of Skaar. GPLv2 or later.
// SURF terminal frontend.
//   Picture: the kitty graphics protocol (kitty, Ghostty, WezTerm...) shows real pixels; anything else with
//            truecolor gets two pixels per cell with the upper half block character.
//   Keys:    the kitty keyboard protocol reports key releases, so holding A and turning works like a game.
//            Without it, a key counts as held while the terminal keeps repeating it.
//   Mouse:   any-motion SGR mouse reports turn the view; the pointer near the left/right edge keeps turning.
#include "frontends.h"

#ifdef _WIN32
// Windows consoles don't have the POSIX terminal calls this frontend is built on, so there `surf` opens the window.
#include <cstdio>

namespace surf {
int RunTerminal(Game& game, const FrontOptions& fo) {
    if (WindowAvailable()) return RunWindow(game, fo);
    std::fputs("surf: on Windows surf plays in a window, and this build has no SDL2\n", stderr);
    return 1;
}
}  // namespace surf
#else

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#include <cctype>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace surf {
namespace {

// ---------------------------------------------------------------- tty state

termios g_saved;
bool g_rawOn = false;
volatile sig_atomic_t g_resized = 1;
volatile sig_atomic_t g_quit = 0;
bool g_kittyKeys = false;
bool g_graphics = false;

void WriteAll(const char* p, size_t n) {
    while (n > 0) {
        ssize_t w = ::write(STDOUT_FILENO, p, n);
        if (w < 0) {
            if (errno == EINTR || errno == EAGAIN) {
                pollfd pf{STDOUT_FILENO, POLLOUT, 0};
                ::poll(&pf, 1, 50);
                continue;
            }
            return;
        }
        p += w;
        n -= static_cast<size_t>(w);
    }
}
void WriteStr(const std::string& s) { WriteAll(s.data(), s.size()); }

void RestoreTerminal() {
    if (!g_rawOn) return;
    std::string s;
    if (g_graphics) s += "\x1b_Ga=d,d=A,q=2\x1b\\";
    if (g_kittyKeys) s += "\x1b[<u";
    s += "\x1b[?1003l\x1b[?1006l\x1b[?1016l\x1b[?2026l\x1b[0m\x1b[?7h\x1b[?25h\x1b[?1049l";
    WriteStr(s);
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &g_saved);
    g_rawOn = false;
}

void OnSignal(int sig) {
    if (sig == SIGWINCH) {
        g_resized = 1;
        return;
    }
    g_quit = 1;
}

bool EnterRaw() {
    if (tcgetattr(STDIN_FILENO, &g_saved) != 0) return false;
    termios t = g_saved;
    t.c_iflag &= ~static_cast<tcflag_t>(BRKINT | ICRNL | INPCK | ISTRIP | IXON);
    t.c_oflag &= ~static_cast<tcflag_t>(OPOST);
    t.c_cflag |= CS8;
    t.c_lflag &= ~static_cast<tcflag_t>(ECHO | ICANON | IEXTEN | ISIG);
    t.c_cc[VMIN] = 0;
    t.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &t) != 0) return false;
    g_rawOn = true;
    std::atexit(RestoreTerminal);
    struct sigaction sa {};
    sa.sa_handler = OnSignal;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGWINCH, &sa, nullptr);
    sigaction(SIGINT, &sa, nullptr);
    sigaction(SIGTERM, &sa, nullptr);
    sigaction(SIGHUP, &sa, nullptr);
    return true;
}

double Now() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::string ReadAvailable(int timeoutMs) {
    std::string out;
    pollfd pf{STDIN_FILENO, POLLIN, 0};
    if (::poll(&pf, 1, timeoutMs) <= 0) return out;
    char buf[4096];
    for (;;) {
        ssize_t n = ::read(STDIN_FILENO, buf, sizeof buf);
        if (n <= 0) break;
        out.append(buf, static_cast<size_t>(n));
        if (::poll(&pf, 1, 0) <= 0) break;
    }
    return out;
}

const char kB64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
void Base64(const unsigned char* p, size_t n, std::string& out) {
    out.reserve(out.size() + (n + 2) / 3 * 4);
    size_t i = 0;
    for (; i + 2 < n; i += 3) {
        uint32_t v = (static_cast<uint32_t>(p[i]) << 16) | (static_cast<uint32_t>(p[i + 1]) << 8) | p[i + 2];
        out += kB64[(v >> 18) & 63];
        out += kB64[(v >> 12) & 63];
        out += kB64[(v >> 6) & 63];
        out += kB64[v & 63];
    }
    if (i < n) {
        uint32_t v = static_cast<uint32_t>(p[i]) << 16;
        if (i + 1 < n) v |= static_cast<uint32_t>(p[i + 1]) << 8;
        out += kB64[(v >> 18) & 63];
        out += kB64[(v >> 12) & 63];
        out += i + 1 < n ? kB64[(v >> 6) & 63] : '=';
        out += '=';
    }
}

// ---------------------------------------------------------------- capability probe

struct Caps {
    bool kittyKeys = false;
    bool graphics = false;
    bool shm = false;
    bool pixelMouse = false;
};

std::string ShmName(unsigned n) {
    char name[32];
    std::snprintf(name, sizeof name, "/surf.%d.%u", static_cast<int>(getpid()) % 100000, n);
    return name;
}

// Writes `data` to a new POSIX shared memory object; the terminal unlinks it after reading.
bool ShmWrite(const std::string& name, const unsigned char* data, size_t n) {
    int fd = shm_open(name.c_str(), O_CREAT | O_RDWR | O_EXCL, 0600);
    if (fd < 0) return false;
    if (ftruncate(fd, static_cast<off_t>(n)) != 0) {
        close(fd);
        shm_unlink(name.c_str());
        return false;
    }
    void* p = mmap(nullptr, n, PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (p == MAP_FAILED) {
        shm_unlink(name.c_str());
        return false;
    }
    std::memcpy(p, data, n);
    munmap(p, n);
    return true;
}

Caps Probe() {
    Caps c;
    const char* forced = std::getenv("SURF_TERM_MODE");
    bool tmux = std::getenv("TMUX") != nullptr;
    std::string q = "\x1b[?u\x1b[?1016$p";
    std::string shmName = ShmName(999999);
    const unsigned char px[3] = {0, 0, 0};
    bool shmMade = false;
    if (!tmux) {
        q += "\x1b_Gi=31,s=1,v=1,a=q,t=d,f=24;AAAA\x1b\\";
        shmMade = ShmWrite(shmName, px, 3);
        if (shmMade) {
            std::string b;
            Base64(reinterpret_cast<const unsigned char*>(shmName.data()), shmName.size(), b);
            q += "\x1b_Gi=32,s=1,v=1,a=q,t=s,f=24,S=3;" + b + "\x1b\\";
        }
    }
    q += "\x1b[c";
    WriteStr(q);
    // The DA1 reply (CSI ? ... c) comes last; every terminal answers it.
    auto hasDA1 = [](const std::string& r) {
        for (size_t p = r.find("\x1b[?"); p != std::string::npos; p = r.find("\x1b[?", p + 1)) {
            size_t e = p + 3;
            while (e < r.size() && (std::isdigit(static_cast<unsigned char>(r[e])) || r[e] == ';')) ++e;
            if (e < r.size() && r[e] == 'c') return true;
        }
        return false;
    };
    std::string in;
    double end = Now() + 0.8;
    while (Now() < end && !hasDA1(in)) in += ReadAvailable(30);
    if (shmMade) shm_unlink(shmName.c_str());  // in case the terminal didn't read it
    // Kitty keyboard reply: CSI ? flags u
    for (size_t p = in.find("\x1b[?"); p != std::string::npos; p = in.find("\x1b[?", p + 1)) {
        size_t e = p + 3;
        while (e < in.size() && (std::isdigit(static_cast<unsigned char>(in[e])) || in[e] == ';')) ++e;
        if (e < in.size() && in[e] == 'u') c.kittyKeys = true;
        if (e + 1 < in.size() && in[e] == '$' && in[e + 1] == 'y' && in.compare(p, 8, "\x1b[?1016;") == 0) {
            char v = in[p + 8];
            c.pixelMouse = v == '1' || v == '2';
        }
    }
    c.graphics = in.find("i=31;OK") != std::string::npos;
    c.shm = in.find("i=32;OK") != std::string::npos;
    if (forced && std::strcmp(forced, "halfblock") == 0) c.graphics = false;
    if (forced && std::strcmp(forced, "graphics") == 0) c.graphics = true;
    return c;
}

// ---------------------------------------------------------------- input

enum KeyId : int {
    kKeyW, kKeyA, kKeyS, kKeyD, kKeySpace, kKeyLeft, kKeyRight, kKeyUp, kKeyDown, kKeyCount
};

struct KeyState {
    bool down = false;     // kitty protocol: exact
    double until = 0;      // legacy: held until this time
    int repeats = 0;
};

struct TermInput {
    KeyState keys[kKeyCount];
    bool kitty = false;
    // mouse
    bool haveMouse = false;
    int mx = 0, my = 0;
    int mouseDx = 0, mouseDy = 0;
    bool lmb = false;

    bool Held(int k, double now) const { return kitty ? keys[k].down : now < keys[k].until; }

    void Key(int k, int event, double now) {
        KeyState& s = keys[k];
        if (kitty) {
            s.down = event != 3;
            return;
        }
        // Legacy: the first press holds through the OS repeat delay; repeats extend it briefly.
        bool repeating = now < s.until;
        s.repeats = repeating ? s.repeats + 1 : 0;
        s.until = now + (s.repeats == 0 ? 0.55 : 0.12);
    }
};

int KeyFromCodepoint(int cp) {
    switch (cp) {
        case 'w': case 'W': return kKeyW;
        case 'a': case 'A': return kKeyA;
        case 's': case 'S': return kKeyS;
        case 'd': case 'D': return kKeyD;
        case ' ': return kKeySpace;
        default: return -1;
    }
}

// One key press (or release) with an optional action for presses.
void HandleKey(int cp, int event, bool ctrl, TermInput& ti, Input& in, bool& quit, double now) {
    if (ctrl && (cp == 'c' || cp == 'q' || cp == 'd')) {
        if (event != 3) quit = true;
        return;
    }
    int k = KeyFromCodepoint(cp);
    if (k >= 0) ti.Key(k, event, now);
    if (event == 3 || event == 2) return;  // actions fire on the first press only
    switch (cp) {
        case 27: in.back = true; break;
        case 'r': case 'R': in.restart = true; break;
        case 'q': case 'Q': in.nextItem = true; break;
        case 'f': case 'F': in.inspect = true; break;
        case 'h': case 'H': in.hudStyle = true; break;
        case 13: case 10: case ' ': in.confirm = true; break;
        case 'w': case 'W': in.up = true; break;
        case 's': case 'S': in.down = true; break;
        default:
            if (cp >= '1' && cp <= '9') in.pick = cp - '1';
            break;
    }
}

void HandleArrow(char fin, int event, TermInput& ti, Input& in, double now) {
    int k = fin == 'A' ? kKeyUp : fin == 'B' ? kKeyDown : fin == 'C' ? kKeyRight : kKeyLeft;
    ti.Key(k, event, now);
    if (event == 1 || event == 0) {
        if (fin == 'A') in.up = true;
        if (fin == 'B') in.down = true;
    }
}

// Parses everything the terminal sent this frame.
void ParseInput(const std::string& s, TermInput& ti, Input& in, bool& quit, double now) {
    size_t i = 0;
    while (i < s.size()) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == 0x1b) {
            if (i + 1 >= s.size()) {  // a lone ESC: the Escape key (legacy)
                HandleKey(27, 1, false, ti, in, quit, now);
                ++i;
                continue;
            }
            char n = s[i + 1];
            if (n == '_' || n == 'P' || n == ']') {  // APC / DCS / OSC: skip to ST
                size_t e = s.find("\x1b\\", i + 2);
                size_t bel = n == ']' ? s.find('\a', i + 2) : std::string::npos;
                if (bel != std::string::npos && (e == std::string::npos || bel < e)) e = bel - 1;
                i = e == std::string::npos ? s.size() : e + 2;
                continue;
            }
            if (n == 'O' && i + 2 < s.size()) {  // SS3 arrows
                char f = s[i + 2];
                if (f >= 'A' && f <= 'D') HandleArrow(f, 1, ti, in, now);
                i += 3;
                continue;
            }
            if (n != '[') {  // Alt+key or a stray ESC
                HandleKey(27, 1, false, ti, in, quit, now);
                ++i;
                continue;
            }
            size_t j = i + 2;
            while (j < s.size() && !(s[j] >= 0x40 && s[j] <= 0x7e)) ++j;
            if (j >= s.size()) break;
            std::string params = s.substr(i + 2, j - i - 2);
            char fin = s[j];
            i = j + 1;
            if (!params.empty() && params[0] == '<' && (fin == 'M' || fin == 'm')) {  // SGR mouse
                int b = 0, x = 0, y = 0;
                if (std::sscanf(params.c_str() + 1, "%d;%d;%d", &b, &x, &y) == 3) {
                    if (ti.haveMouse) {
                        ti.mouseDx += x - ti.mx;
                        ti.mouseDy += y - ti.my;
                    }
                    ti.haveMouse = true;
                    ti.mx = x;
                    ti.my = y;
                    if ((b & 3) == 0 && !(b & 32) && !(b & 64)) ti.lmb = fin == 'M';
                }
                continue;
            }
            if (!params.empty() && params[0] == '?') continue;  // replies to queries
            // "119;1:3" -> {{119}, {1, 3}}: key code, then modifiers:event.
            std::vector<std::vector<int>> f(1);
            int cur = -1;
            for (char ch : params) {
                if (ch >= '0' && ch <= '9') {
                    cur = (cur < 0 ? 0 : cur * 10) + (ch - '0');
                } else if (ch == ':' || ch == ';') {
                    f.back().push_back(std::max(cur, 0));
                    cur = -1;
                    if (ch == ';') f.emplace_back();
                }
            }
            f.back().push_back(std::max(cur, 0));
            int mods = f.size() > 1 && f[1][0] > 0 ? f[1][0] - 1 : 0;
            int event = f.size() > 1 && f[1].size() > 1 && f[1][1] > 0 ? f[1][1] : 1;
            bool ctrl = (mods & 4) != 0;
            if (fin == 'u') {
                int cp = f[0][0];
                if (cp >= 'A' && cp <= 'Z' && !(mods & 1)) cp += 32;
                if (cp == 57399 || cp == 57414) cp = 13;  // keypad enter
                HandleKey(cp, event, ctrl, ti, in, quit, now);
            } else if (fin >= 'A' && fin <= 'D') {
                HandleArrow(fin, event, ti, in, now);
            }
            continue;
        }
        if (c == 3 || c == 17) {  // Ctrl+C, Ctrl+Q
            quit = true;
        } else if (c == 13 || c == 10) {
            HandleKey(13, 1, false, ti, in, quit, now);
        } else if (c == 9) {
            // Tab: nothing in the terminal
        } else if (c >= 32 && c < 127) {
            HandleKey(c, 1, false, ti, in, quit, now);
        }
        ++i;
    }
}

// ---------------------------------------------------------------- output

struct Cell {
    Rgb top = 0, bottom = 0, fg = 0;
    uint32_t ch = 0;  // 0 = half block
    bool operator==(const Cell& o) const { return top == o.top && bottom == o.bottom && fg == o.fg && ch == o.ch; }
};

void AppendUtf8(std::string& out, uint32_t cp) {
    if (cp < 0x80) {
        out += static_cast<char>(cp);
    } else if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

void AppendColor(std::string& out, bool bg, Rgb c) {
    char buf[32];
    int n = std::snprintf(buf, sizeof buf, "\x1b[%d;2;%d;%d;%dm", bg ? 48 : 38, R(c), G(c), B(c));
    out.append(buf, static_cast<size_t>(n));
}

// Half-block frame with the HUD text as real characters. Only changed cells are sent.
void DrawHalfBlock(const Framebuffer& fb, const Hud& hud, int cols, int rows, std::vector<Cell>& prev, bool full,
                   std::string& out) {
    std::vector<Cell> cells(static_cast<size_t>(cols * rows));
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < cols; ++x) {
            Cell& c = cells[static_cast<size_t>(y * cols + x)];
            c.top = fb.color[static_cast<size_t>((2 * y) * fb.w + x)];
            c.bottom = fb.color[static_cast<size_t>((2 * y + 1) * fb.w + x)];
        }
    }
    for (const HudText& t : hud.texts) {
        int len = static_cast<int>(t.text.size());
        int x = static_cast<int>(t.x * static_cast<float>(cols) + 0.5f);
        if (t.align == 0) x -= len / 2;
        if (t.align > 0) x -= len;
        int y = static_cast<int>(t.y * static_cast<float>(rows));
        if (y < 0 || y >= rows) continue;
        for (int i = 0; i < len; ++i) {
            int cx = x + i;
            if (cx < 0 || cx >= cols) continue;
            Cell& c = cells[static_cast<size_t>(y * cols + cx)];
            Rgb mid = MixRgb(c.top, c.bottom, 0.5f);
            Rgb bg = hud.lightBg ? MixRgb(mid, MakeRgb(255, 255, 255), 0.5f) : ScaleRgb(mid, 0.45f);
            c.top = c.bottom = bg;
            c.fg = t.color;
            c.ch = static_cast<unsigned char>(t.text[static_cast<size_t>(i)]);
        }
    }
    if (prev.size() != cells.size()) {
        prev.assign(cells.size(), Cell{1, 1, 1, 1});
        full = true;
    }
    int curX = -1, curY = -1;
    Rgb curFg = 0xFFFFFFFF, curBg = 0xFFFFFFFF;
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < cols; ++x) {
            size_t idx = static_cast<size_t>(y * cols + x);
            const Cell& c = cells[idx];
            if (!full && c == prev[idx]) continue;
            if (curY != y || curX != x) {
                char buf[24];
                int n = std::snprintf(buf, sizeof buf, "\x1b[%d;%dH", y + 1, x + 1);
                out.append(buf, static_cast<size_t>(n));
            }
            if (c.ch) {
                if (curBg != c.top) AppendColor(out, true, curBg = c.top);
                if (curFg != c.fg) AppendColor(out, false, curFg = c.fg);
                AppendUtf8(out, c.ch);
            } else if (c.top == c.bottom) {
                if (curBg != c.top) AppendColor(out, true, curBg = c.top);
                out += ' ';
            } else {
                if (curFg != c.top) AppendColor(out, false, curFg = c.top);
                if (curBg != c.bottom) AppendColor(out, true, curBg = c.bottom);
                AppendUtf8(out, 0x2580);  // upper half block
            }
            curX = x + 1;
            curY = y;
            prev[idx] = c;
        }
    }
}

// Kitty graphics: one RGB image covering the whole window, replaced every frame.
void DrawGraphics(const Framebuffer& fb, int cols, int rows, bool shm, unsigned& serial, std::vector<unsigned char>& rgb,
                  std::string& out) {
    rgb.resize(static_cast<size_t>(fb.w * fb.h * 3));
    for (size_t i = 0; i < fb.color.size(); ++i) {
        rgb[i * 3 + 0] = static_cast<unsigned char>(R(fb.color[i]));
        rgb[i * 3 + 1] = static_cast<unsigned char>(G(fb.color[i]));
        rgb[i * 3 + 2] = static_cast<unsigned char>(B(fb.color[i]));
    }
    char head[160];
    std::snprintf(head, sizeof head, "a=T,i=7,p=1,f=24,s=%d,v=%d,c=%d,r=%d,C=1,q=2", fb.w, fb.h, cols, rows);
    out += "\x1b[H";
    if (shm) {
        std::string name = ShmName(serial++ % 1000000);
        if (ShmWrite(name, rgb.data(), rgb.size())) {
            std::string b;
            Base64(reinterpret_cast<const unsigned char*>(name.data()), name.size(), b);
            out += "\x1b_G";
            out += head;
            out += ",t=s,S=" + std::to_string(rgb.size()) + ";" + b + "\x1b\\";
            return;
        }
    }
    std::string b;
    Base64(rgb.data(), rgb.size(), b);
    const size_t chunk = 4096;
    for (size_t off = 0; off < b.size(); off += chunk) {
        bool more = off + chunk < b.size();
        out += "\x1b_G";
        if (off == 0) {
            out += head;
            out += ",";
        }
        out += more ? "m=1;" : "m=0;";
        out.append(b, off, std::min(chunk, b.size() - off));
        out += "\x1b\\";
    }
}

}  // namespace

int RunTerminal(Game& game, const FrontOptions& fo) {
    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
        std::fprintf(stderr, "surf: needs an interactive terminal (or run `surf --window`).\n");
        return 1;
    }
    if (!EnterRaw()) {
        std::fprintf(stderr, "surf: can't switch the terminal to raw mode.\n");
        return 1;
    }
    WriteStr("\x1b[?1049h\x1b[?25l\x1b[?7l\x1b[2J");
    Caps caps = Probe();
    g_graphics = caps.graphics && !fo.halfBlock;
    g_kittyKeys = caps.kittyKeys;
    std::string setup;
    if (g_kittyKeys) setup += "\x1b[>11u";  // disambiguate + event types + all keys as escape codes
    setup += "\x1b[?1003h\x1b[?1006h";
    if (caps.pixelMouse) setup += "\x1b[?1016h";
    WriteStr(setup);

    // Only worth a word when keys are limited (no key-up events in this terminal).
    game.SetStatus(g_kittyKeys ? "" : "BASIC KEYS HERE. SURF WINDOW FEELS BETTER");

    TermInput ti;
    ti.kitty = g_kittyKeys;
    Framebuffer fb;
    std::vector<Cell> prevCells;
    std::vector<unsigned char> rgb;
    unsigned serial = 0;
    int cols = 80, rows = 24, xpix = 0, ypix = 0;
    bool full = true;
    double last = Now();
    int frames = 0;
    bool quit = false;
    const double frameTime = 1.0 / 60.0;
    std::string out;

    while (!quit && !g_quit && !game.Quit()) {
        if (g_resized) {
            g_resized = 0;
            winsize ws{};
            if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) {
                cols = ws.ws_col;
                rows = ws.ws_row;
                xpix = ws.ws_xpixel;
                ypix = ws.ws_ypixel;
            }
            if (g_graphics) {
                if (xpix <= 0 || ypix <= 0) {
                    xpix = cols * 9;
                    ypix = rows * 18;
                }
                int h = std::max(144, std::min(300, ypix / 2));
                int w = std::max(160, h * xpix / std::max(1, ypix));
                fb.Resize(w, h);
            } else {
                fb.Resize(cols, rows * 2);
            }
            prevCells.clear();
            full = true;
            WriteStr("\x1b[2J");
        }

        double now = Now();
        double wait = frameTime - (now - last);
        std::string raw = ReadAvailable(wait > 0 ? static_cast<int>(wait * 1000) : 0);
        now = Now();
        double dt = now - last;
        last = now;

        Input in;
        ParseInput(raw, ti, in, quit, now);
        in.hold[kForward] = ti.Held(kKeyW, now);
        in.hold[kBack] = ti.Held(kKeyS, now);
        in.hold[kLeft] = ti.Held(kKeyA, now);
        in.hold[kRight] = ti.Held(kKeyD, now);
        in.hold[kJump] = ti.Held(kKeySpace, now) || ti.lmb;
        in.hold[kTurnLeft] = ti.Held(kKeyLeft, now);
        in.hold[kTurnRight] = ti.Held(kKeyRight, now);
        in.hold[kLookUp] = ti.Held(kKeyUp, now) && !game.InMenu();
        in.hold[kLookDown] = ti.Held(kKeyDown, now) && !game.InMenu();
        if (game.InMenu()) in.hold[kJump] = false;
        // Mouse: deltas turn the view; resting near a side edge keeps turning.
        float perUnit = (caps.pixelMouse ? 0.0045f : 0.035f) * fo.termMouseSens;
        if (!game.InMenu()) {
            in.yaw -= static_cast<float>(ti.mouseDx) * perUnit;
            in.pitch -= static_cast<float>(ti.mouseDy) * perUnit * (caps.pixelMouse ? 1.0f : 2.0f);
            if (ti.haveMouse) {
                float fx = static_cast<float>(ti.mx) / static_cast<float>(caps.pixelMouse ? std::max(1, xpix) : cols);
                const float edge = 0.06f;
                if (fx < edge) in.yaw += 2.2f * fo.termMouseSens * static_cast<float>(dt) * (1.0f - fx / edge);
                if (fx > 1.0f - edge) in.yaw -= 2.2f * fo.termMouseSens * static_cast<float>(dt) * (1.0f - (1.0f - fx) / edge);
            }
        }
        ti.mouseDx = ti.mouseDy = 0;

        game.Update(dt, in);

        SceneView sv;
        game.View(sv);
        RenderScene(game.CurrentMap(), sv, fb);
        Hud hud;
        game.BuildHud(hud);
        DrawHud(hud, fb, g_graphics);
        PostProcess(fb, fo.dither && g_graphics);

        out.clear();
        out += "\x1b[?2026h";
        if (g_graphics) {
            DrawGraphics(fb, cols, rows, caps.shm, serial, rgb, out);
        } else {
            DrawHalfBlock(fb, hud, cols, rows, prevCells, full, out);
            full = false;
        }
        out += "\x1b[?2026l";
        WriteStr(out);
        if (fo.frames > 0 && ++frames >= fo.frames) break;
    }
    RestoreTerminal();
    return 0;
}

}  // namespace surf

#endif  // _WIN32
