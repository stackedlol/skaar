// This file is part of Skaar. GPLv2 or later.
#include "agent.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string_view>
#include <utility>
#include <vector>

namespace surf {
namespace {

namespace fs = std::filesystem;

// ---------------------------------------------------------------- a small JSON reader

struct JVal {
    enum Type { Null, Bool, Num, Str, Arr, Obj } type = Null;
    double num = 0;
    bool b = false;
    std::string str;
    std::vector<JVal> arr;
    std::vector<std::pair<std::string, JVal>> obj;

    const JVal* Get(std::string_view key) const {
        if (type != Obj) return nullptr;
        for (const auto& kv : obj) {
            if (kv.first == key) return &kv.second;
        }
        return nullptr;
    }
    std::string_view S(std::string_view key) const {
        const JVal* v = Get(key);
        return v && v->type == Str ? std::string_view(v->str) : std::string_view();
    }
    double N(std::string_view key) const {
        const JVal* v = Get(key);
        return v && v->type == Num ? v->num : 0.0;
    }
};

class JParser {
public:
    explicit JParser(std::string_view s) : p_(s.data()), e_(s.data() + s.size()) {}
    bool Parse(JVal& out) {
        bool ok = Value(out, 0);
        Ws();
        return ok;
    }

private:
    void Ws() {
        while (p_ < e_ && (*p_ == ' ' || *p_ == '\t' || *p_ == '\n' || *p_ == '\r')) ++p_;
    }
    bool Lit(std::string_view w) {
        if (static_cast<size_t>(e_ - p_) < w.size() || std::string_view(p_, w.size()) != w) return false;
        p_ += w.size();
        return true;
    }
    bool String(std::string& out) {
        if (p_ >= e_ || *p_ != '"') return false;
        ++p_;
        while (p_ < e_ && *p_ != '"') {
            char c = *p_++;
            if (c != '\\') {
                out.push_back(c);
                continue;
            }
            if (p_ >= e_) return false;
            char esc = *p_++;
            switch (esc) {
                case 'n': out.push_back('\n'); break;
                case 't': out.push_back('\t'); break;
                case 'r': out.push_back('\r'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'u':
                    if (e_ - p_ < 4) return false;
                    p_ += 4;
                    out.push_back('?');  // not needed for anything shown
                    break;
                default: out.push_back(esc); break;
            }
        }
        if (p_ >= e_) return false;
        ++p_;
        return true;
    }
    bool Value(JVal& v, int depth) {
        if (depth > 64) return false;
        Ws();
        if (p_ >= e_) return false;
        char c = *p_;
        if (c == '{') {
            ++p_;
            v.type = JVal::Obj;
            Ws();
            if (p_ < e_ && *p_ == '}') {
                ++p_;
                return true;
            }
            while (true) {
                Ws();
                std::string key;
                if (!String(key)) return false;
                Ws();
                if (p_ >= e_ || *p_ != ':') return false;
                ++p_;
                v.obj.emplace_back(std::move(key), JVal{});
                if (!Value(v.obj.back().second, depth + 1)) return false;
                Ws();
                if (p_ < e_ && *p_ == ',') {
                    ++p_;
                    continue;
                }
                if (p_ < e_ && *p_ == '}') {
                    ++p_;
                    return true;
                }
                return false;
            }
        }
        if (c == '[') {
            ++p_;
            v.type = JVal::Arr;
            Ws();
            if (p_ < e_ && *p_ == ']') {
                ++p_;
                return true;
            }
            while (true) {
                v.arr.emplace_back();
                if (!Value(v.arr.back(), depth + 1)) return false;
                Ws();
                if (p_ < e_ && *p_ == ',') {
                    ++p_;
                    continue;
                }
                if (p_ < e_ && *p_ == ']') {
                    ++p_;
                    return true;
                }
                return false;
            }
        }
        if (c == '"') {
            v.type = JVal::Str;
            return String(v.str);
        }
        if (Lit("true")) {
            v.type = JVal::Bool;
            v.b = true;
            return true;
        }
        if (Lit("false")) {
            v.type = JVal::Bool;
            return true;
        }
        if (Lit("null")) return true;
        const char* start = p_;
        while (p_ < e_ && (std::isdigit(static_cast<unsigned char>(*p_)) || *p_ == '-' || *p_ == '+' || *p_ == '.' ||
                           *p_ == 'e' || *p_ == 'E')) {
            ++p_;
        }
        if (p_ == start) return false;
        v.type = JVal::Num;
        v.num = std::strtod(std::string(start, p_).c_str(), nullptr);
        return true;
    }

    const char* p_;
    const char* e_;
};

// ---------------------------------------------------------------- helpers

double NowEpoch() {
    using namespace std::chrono;
    return duration<double>(system_clock::now().time_since_epoch()).count();
}

double Monotonic() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

// "2026-12-15T04:37:16.344Z" -> seconds since the epoch, or 0.
double ParseIso(std::string_view s) {
    int Y = 0, M = 0, D = 0, h = 0, m = 0;
    double sec = 0;
    std::string tmp(s);
    if (std::sscanf(tmp.c_str(), "%d-%d-%dT%d:%d:%lf", &Y, &M, &D, &h, &m, &sec) != 6) return 0;
    std::tm tm{};
    tm.tm_year = Y - 1900;
    tm.tm_mon = M - 1;
    tm.tm_mday = D;
    tm.tm_hour = h;
    tm.tm_min = m;
    tm.tm_sec = 0;
#ifdef _WIN32
    std::time_t t = _mkgmtime(&tm);
#else
    std::time_t t = timegm(&tm);
#endif
    return static_cast<double>(t) + sec;
}

std::string Upper(std::string_view s) {
    std::string out(s);
    for (char& c : out) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return out;
}

// claude-opus-5-5 -> OPUS 5.5; claude-sonnet-4-5-20250929 -> SONNET 4.5.
std::string ModelName(std::string_view id) {
    std::string words, version;
    size_t i = 0;
    while (i < id.size()) {
        size_t j = id.find('-', i);
        if (j == std::string_view::npos) j = id.size();
        std::string_view part = id.substr(i, j - i);
        bool digits = !part.empty() && std::all_of(part.begin(), part.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)); });
        if (digits && part.size() <= 2) {
            version += (version.empty() ? "" : ".") + std::string(part);
        } else if (!digits && part != "claude" && !part.empty()) {
            words += (words.empty() ? "" : " ") + Upper(part);
        }
        i = j + 1;
    }
    if (words.empty()) return Upper(id);
    return version.empty() ? words : words + " " + version;
}

// mcp__server__tool_name -> TOOL NAME; Bash -> BASH.
std::string ToolName(std::string_view name) {
    size_t k = name.rfind("__");
    if (k != std::string_view::npos) name = name.substr(k + 2);
    std::string out = Upper(name);
    std::replace(out.begin(), out.end(), '_', ' ');
    if (out.size() > 14) out.resize(14);
    return out;
}

std::string ReadTail(const std::string& path, uint64_t size, uint64_t maxBytes) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return {};
    uint64_t start = size > maxBytes ? size - maxBytes : 0;
    f.seekg(static_cast<std::streamoff>(start));
    std::string data(static_cast<size_t>(size - start), '\0');
    f.read(data.data(), static_cast<std::streamsize>(data.size()));
    data.resize(static_cast<size_t>(f.gcount()));
    if (start > 0) {
        size_t nl = data.find('\n');  // drop the partial first line
        data.erase(0, nl == std::string::npos ? data.size() : nl + 1);
    }
    return data;
}

}  // namespace

AgentStatus AgentWatch::ParseTail(const std::string& tail, double nowEpoch) {
    AgentStatus st;
    bool haveLast = false, haveModel = false;
    double lastTs = 0;
    size_t end = tail.size();
    while (end > 0 && !(haveLast && haveModel)) {
        size_t begin = tail.rfind('\n', end - 1);
        begin = begin == std::string::npos ? 0 : begin + 1;
        std::string_view line(tail.data() + begin, end - begin);
        end = begin > 0 ? begin - 1 : 0;
        if (line.find("\"message\"") == std::string_view::npos || line.find("\"role\"") == std::string_view::npos) {
            if (begin == 0) break;
            continue;
        }
        JVal root;
        if (!JParser(line).Parse(root) || root.type != JVal::Obj) {
            if (begin == 0) break;
            continue;
        }
        const JVal* msg = root.Get("message");
        if (!msg || msg->type != JVal::Obj) continue;
        std::string_view role = msg->S("role");
        const JVal* content = msg->Get("content");
        if (!haveLast && (role == "assistant" || role == "user")) {
            haveLast = true;
            lastTs = ParseIso(root.S("timestamp"));
            const JVal* side = root.Get("isSidechain");
            bool sidechain = side && side->type == JVal::Bool && side->b;
            st.working = true;
            st.activity = "THINKING";
            if (sidechain) {
                st.activity = "AGENT";
            } else if (role == "assistant") {
                std::string_view stop = msg->S("stop_reason");
                std::string tool;
                if (content && content->type == JVal::Arr) {
                    for (const JVal& c : content->arr) {
                        if (c.S("type") == "tool_use") tool = ToolName(c.S("name"));
                    }
                }
                if (!tool.empty()) {
                    st.activity = tool;
                } else if (stop == "end_turn" || stop == "stop_sequence" || stop == "max_tokens" || stop == "refusal") {
                    st.working = false;
                }
            } else {
                std::string_view text;
                if (content && content->type == JVal::Str) text = content->str;
                if (content && content->type == JVal::Arr && !content->arr.empty() && content->arr[0].S("type") == "text") {
                    text = content->arr[0].S("text");
                }
                if (text.find("[Request interrupted") != std::string_view::npos) st.working = false;
            }
        }
        if (!haveModel && role == "assistant") {
            std::string_view model = msg->S("model");
            if (!model.empty() && model != "<synthetic>") {
                haveModel = true;
                st.model = ModelName(model);
                if (const JVal* u = msg->Get("usage")) {
                    double ctx = u->N("input_tokens") + u->N("cache_creation_input_tokens") + u->N("cache_read_input_tokens");
                    st.contextK = static_cast<int>(ctx / 1000.0 + 0.5);
                }
            }
        }
        if (begin == 0) break;
    }
    st.present = haveLast;
    st.since = lastTs > 0 ? std::max(0.0, nowEpoch - lastTs) : 0;
    return st;
}

std::string AgentWatch::FindLog() const {
    if (const char* p = std::getenv("SURF_AGENT_LOG"); p && *p) return p;
    fs::path root;
    if (const char* c = std::getenv("CLAUDE_CONFIG_DIR"); c && *c) {
        root = c;
    } else if (const char* h = std::getenv("HOME"); h && *h) {
        root = fs::path(h) / ".claude";
#ifdef _WIN32
    } else if (const char* u = std::getenv("USERPROFILE"); u && *u) {
        root = fs::path(u) / ".claude";
#endif
    } else {
        return {};
    }
    const fs::path projects = root / "projects";
    std::error_code ec;
    auto newestIn = [&](const fs::path& dir, fs::file_time_type& best, std::string& bestPath) {
        std::error_code e2;
        for (fs::directory_iterator it(dir, e2), endIt; !e2 && it != endIt; it.increment(e2)) {
            if (it->path().extension() != ".jsonl") continue;
            std::error_code e3;
            auto t = fs::last_write_time(it->path(), e3);
            if (!e3 && (bestPath.empty() || t > best)) {
                best = t;
                bestPath = it->path().string();
            }
        }
    };
    // Claude Code keeps one folder per working directory, named after the path with every other character a dash.
    std::string cwd = fs::current_path(ec).string();
    for (char& c : cwd) {
        if (!std::isalnum(static_cast<unsigned char>(c))) c = '-';
    }
    fs::file_time_type best{};
    std::string bestPath;
    if (!ec) newestIn(projects / cwd, best, bestPath);
    const auto stale = std::chrono::hours(12);
    if (bestPath.empty() || fs::file_time_type::clock::now() - best > stale) {
        for (fs::directory_iterator it(projects, ec), endIt; !ec && it != endIt; it.increment(ec)) {
            if (it->is_directory()) newestIn(it->path(), best, bestPath);
        }
    }
    if (bestPath.empty() || fs::file_time_type::clock::now() - best > stale) return {};
    return bestPath;
}

void AgentWatch::Poll() {
    if (!checkedEnv_) {
        checkedEnv_ = true;
        if (const char* e = std::getenv("SURF_AGENT"); e && (std::string_view(e) == "off" || std::string_view(e) == "0")) {
            disabled_ = true;
        }
    }
    if (disabled_) return;
    const double now = Monotonic();
    if (now - lastScan_ > 3.0) {
        lastScan_ = now;
        std::string p = FindLog();
        if (p != path_) {
            path_ = p;
            size_ = 0;
            mtime_ = 0;
        }
    }
    if (path_.empty()) {
        st_ = AgentStatus{};
        return;
    }
    if (st_.present) st_.since = std::max(0.0, NowEpoch() - lastEventEpoch_);
    if (now - lastRead_ < 0.5) return;
    lastRead_ = now;
    std::error_code ec;
    uint64_t size = fs::file_size(path_, ec);
    if (ec) return;
    int64_t mtime = static_cast<int64_t>(fs::last_write_time(path_, ec).time_since_epoch().count());
    if (ec || (size == size_ && mtime == mtime_)) return;
    size_ = size;
    mtime_ = mtime;
    AgentStatus next;
    for (uint64_t want : {uint64_t{512} << 10, uint64_t{4} << 20}) {
        next = ParseTail(ReadTail(path_, size, want), NowEpoch());
        if (next.present || size <= want) break;
    }
    if (!next.present) return;
    if (haveRead_ && st_.working && !next.working) finished_ = true;
    haveRead_ = true;
    lastEventEpoch_ = NowEpoch() - next.since;
    st_ = next;
}

}  // namespace surf
