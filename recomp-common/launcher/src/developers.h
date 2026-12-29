// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of recomp-common: https://github.com/tmcleroy/recomp-common
//
// Who made a collection's games, for the Library's Developer filter: the names in one text, "||" between them
// (CollectionGame::developer, or games/<id>/game.toml's `developer` through LAUNCHER_CATALOG, launcher.cmake).
#pragma once

#include <algorithm>
#include <cctype>
#include <map>
#include <string>
#include <vector>

namespace recomp::developers {

// The names in a game's text ("Raizing||Eighting": two), each once
inline std::vector<std::string> Split(const std::string& text) {
    std::vector<std::string> list;
    for (size_t at = 0; at <= text.size();) {
        const size_t end = std::min(text.find("||", at), text.size());
        const std::string name = text.substr(at, end - at);
        if (!name.empty() && std::find(list.begin(), list.end(), name) == list.end()) {
            list.push_back(name);
        }
        at = end + 2;
    }
    return list;
}

// The pills of the filter: every developer of two games or more, A to Z, and whether any game is by none of them (the
// Other pill). No pills when they would tell no games apart (all by the same developer, or none by one of two games).
struct Pills {
    std::vector<std::string> names;
    bool other = false;
};

// (`games`: each game's own text)
inline Pills PillsFor(const std::vector<std::string>& games) {
    std::map<std::string, size_t> count;
    for (const std::string& game : games) {
        for (const std::string& name : Split(game)) {
            count[name]++;
        }
    }
    Pills pills;
    bool apart = false;  // (a developer whose games are not all of them)
    for (const auto& [name, made] : count) {
        if (made >= 2) {
            pills.names.push_back(name);
            apart = apart || made < games.size();
        }
    }
    if (!apart) {
        return {};
    }
    const auto lower = [](std::string text) {
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return text;
    };
    std::stable_sort(pills.names.begin(), pills.names.end(), [&](const std::string& a, const std::string& b) { return lower(a) < lower(b); });
    pills.other = std::any_of(games.begin(), games.end(), [&](const std::string& game) {
        const std::vector<std::string> made = Split(game);
        return std::none_of(made.begin(), made.end(), [&](const std::string& name) { return count[name] >= 2; });
    });
    return pills;
}

}  // namespace recomp::developers
