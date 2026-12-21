// This file is part of Skaar. GPLv2 or later.
// SURF agent panel: what the coding agent next to you is doing, read from its local session log.
// Read only and local: SURF tails the newest Claude Code transcript under ~/.claude/projects (or
// $CLAUDE_CONFIG_DIR/projects), preferring the one for the current folder. SURF_AGENT_LOG=<file> picks a log,
// SURF_AGENT=off turns the panel off.
#pragma once

#include <cstdint>
#include <string>

namespace surf {

struct AgentStatus {
    bool present = false;   // a session log was found and read
    bool working = false;   // mid-turn (thinking or running a tool); false = waiting for you
    std::string activity;   // tool name (BASH, EDIT, ...) or THINKING
    double since = 0;       // seconds since the last thing it logged
    std::string model;      // e.g. OPUS 5.5
    int contextK = 0;       // tokens in its context, thousands
};

class AgentWatch {
public:
    // Call often; it re-reads only when the log changes, and looks for a newer log every few seconds.
    void Poll();
    const AgentStatus& Status() const { return st_; }
    // True once each time the agent goes from working to waiting for you.
    bool TakeFinished() {
        bool f = finished_;
        finished_ = false;
        return f;
    }
    // Parse a log tail (exposed for the self-test).
    static AgentStatus ParseTail(const std::string& tail, double nowEpoch);

private:
    std::string FindLog() const;

    AgentStatus st_;
    std::string path_;
    uint64_t size_ = 0;
    int64_t mtime_ = 0;
    double lastScan_ = -1e9, lastRead_ = -1e9;
    double lastEventEpoch_ = 0;
    bool haveRead_ = false;
    bool finished_ = false;
    bool disabled_ = false;
    bool checkedEnv_ = false;
};

}  // namespace surf
