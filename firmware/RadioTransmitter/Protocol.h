#pragma once

#include <stdint.h>
#include <string_view>

namespace protocol {
using Text = std::string_view;
constexpr size_t maxFrame = 64;
constexpr Text prefix = "I1 SET ";

enum class Action { Reject, Identify, Base, Setup, Write };

struct Decision {
    Action action;
    Text response;
    Text line{};
};

constexpr bool validValue(Text key, Text value) {
    if (value.empty()) return false;
    bool decimal = false;
    for (size_t i = 0; i < value.size(); ++i) {
        const char c = value[i];
        if (c >= '0' && c <= '9') continue;
        if (key == "PRT" && ((c >= 'A' && c <= 'Z') || (i && (c == '-' || c == '_')))) continue;
        if ((key == "TX" || key == "RX") && c == '.' && !decimal && i && i + 1 < value.size()) {
            decimal = true;
            continue;
        }
        return false;
    }
    return true;
}

constexpr Decision decide(Text frame, bool setup, bool sampling) {
    if (frame.empty() || frame.size() > maxFrame) return {Action::Reject, "I1 ERR SIZE"};
    for (unsigned char c : frame) {
        if (c < 32 || c > 126) return {Action::Reject, "I1 ERR TEXT"};
    }
    if (!frame.starts_with("I1 ")) return {Action::Reject, "I1 ERR VERSION"};
    if (frame == "I1 ID") return {Action::Identify, setup ? "I1 RTK-TX SETUP" : "I1 RTK-TX BASE"};
    if (frame == "I1 ROUTE BASE") return {Action::Base, "I1 OK BASE"};
    if (frame == "I1 ROUTE SETUP") return {Action::Setup, "I1 OK SETUP"};
    if (!frame.starts_with(prefix)) return {Action::Reject, "I1 ERR COMMAND"};

    const Text line = frame.substr(prefix.size());
    const size_t split = line.find(' ');
    const Text key = line.substr(0, split);
    if (key != "BAUD" && key != "TX" && key != "RX" && key != "PRT") {
        return {Action::Reject, "I1 ERR KEY"};
    }
    if (split == Text::npos || !validValue(key, line.substr(split + 1))) {
        return {Action::Reject, "I1 ERR VALUE"};
    }
    if (!setup) return {Action::Reject, "I1 ERR ROUTE"};
    if (sampling) return {Action::Reject, "I1 ERR BUSY"};
    return {Action::Write, "I1 OK SENT", line};
}

struct Sample {
    bool active = false;
    uint32_t start = 0;
    size_t skip = 0;
    size_t used = 0;
    char preview[20] = "I1 RX ";

    constexpr void begin(uint32_t now, size_t queued) {
        active = true;
        start = now;
        skip = queued;
        used = 0;
        preview[5] = ' ';
    }

    constexpr void observe(uint8_t byte) {
        if (!active) return;
        if (skip) {
            --skip;
        } else if (used < 7) {
            constexpr char hex[] = "0123456789ABCDEF";
            preview[6 + 2 * used] = hex[byte >> 4];
            preview[7 + 2 * used++] = hex[byte & 15];
        } else {
            preview[5] = '+';
        }
    }

    constexpr Text poll(uint32_t now) {
        if (!active || now - start < 2000) return {};
        active = false;
        return used ? Text(preview, 6 + 2 * used) : Text("I1 QUIET");
    }
};
}
