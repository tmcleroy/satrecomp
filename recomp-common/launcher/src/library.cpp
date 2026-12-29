// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of recomp-common: https://github.com/tmcleroy/recomp-common
//
// The Library tab (Layout::Tabs): a collection's games as a grid of pictures, with its search, filters and sorts
// (Filter & Sort). The pane beside it, the game chosen, is App::library_pane (app.cpp).
#include "app.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>

#include "developers.h"
#include "i18n.h"
#include "layout.h"
#include "ui.h"

using launcher::FileCheck;
using layout::kContentMaxWidth;
using recomp::Tr;
using recomp::i18n::TrFormat;
using ui::Font;
using ui::px;

// The Library's order (launcher.ini [games] library_sort): "" the collection's (each series together, as order_ has
// it), "name", "played" (by its log's time; never played last), "released" (when it came out; not known last) or
// "added" (when it was added to the collection, the newest first; not known last); library_sort_down=1 the other way.
// A game's mods stay right after it.
std::string App::library_sort_by() const {
    const std::string by = prefs_.get("games", "library_sort");
    return by == "name" || by == "played" || by == "released" || by == "added" ? by : std::string();
}

bool App::library_sort_down() const {
    const std::string down = prefs_.get("games", "library_sort_down");
    const std::string by = library_sort_by();
    return down.empty() ? by == "played" || by == "added" : down == "1";
}

void App::library_sort(std::vector<size_t>& games) {
    const std::string by = library_sort_by();
    const bool down = library_sort_down();
    if (by.empty()) {
        return;
    }
    if (by == "played" && ImGui::GetTime() >= played_checked_) {
        played_checked_ = ImGui::GetTime() + 3.0;  // (looked at again every few seconds: a game just quit moves up)
        for (const auto& one : slots_) {
            std::error_code error;
            const auto when = std::filesystem::last_write_time(one->folder / "logs" / "game.log", error);
            played_[one->id] = error ? 0 : static_cast<long long>(when.time_since_epoch().count());
        }
    }
    // (each game with its mods after it: one unit; a mod whose game isn't shown is one by itself)
    std::vector<std::vector<size_t>> units;
    for (size_t which : games) {
        const size_t base = mod_base(which);
        if (base != std::string::npos && !units.empty() && units.back().front() == base) {
            units.back().push_back(which);
        } else {
            units.push_back({which});
        }
    }
    const auto lower = [](std::string text) {
        std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return text;
    };
    // (a game's tile holds its versions and mods while they are folded in: when any of them was played)
    const bool fold = fold_versions();
    const auto last = [&](const std::vector<size_t>& unit) {
        long long most = 0;
        const auto take = [&](size_t which) {
            const auto at = played_.find(slots_[which]->id);
            most = std::max(most, at == played_.end() ? 0LL : at->second);
        };
        for (size_t which : unit) {
            take(which);
            if (fold) {
                for (size_t one : mods_in_library(which)) {
                    take(one);
                }
            }
        }
        return most;
    };
    // (`down`: the other way; a game never played last either way)
    std::stable_sort(units.begin(), units.end(), [&](const std::vector<size_t>& a, const std::vector<size_t>& b) {
        const Slot &x = *slots_[a.front()], &y = *slots_[b.front()];
        if (by == "played") {
            const long long p = last(a), q = last(b);
            if ((p == 0) != (q == 0)) {
                return q == 0;
            }
            if (p != q) {
                return down ? p > q : p < q;
            }
        } else if (by == "released") {
            if (x.released.empty() != y.released.empty()) {
                return y.released.empty();
            }
            if (x.released != y.released) {
                return down ? x.released > y.released : x.released < y.released;
            }
        } else if (by == "added") {
            if (x.added.empty() != y.added.empty()) {
                return y.added.empty();
            }
            if (x.added != y.added) {
                return down ? x.added > y.added : x.added < y.added;
            }
        } else if (lower(x.name) != lower(y.name)) {
            return down ? lower(x.name) > lower(y.name) : lower(x.name) < lower(y.name);
        }
        return lower(x.name) < lower(y.name);
    });
    games.clear();
    for (const auto& unit : units) {
        games.insert(games.end(), unit.begin(), unit.end());
    }
}

// The Library tab: the games as a grid of pictures, the one chosen beside it (Play, its switches, its page)
void App::library_grid(float width) {
    const ui::Palette& p = ui::palette();
    ImDrawList* list = ImGui::GetWindowDrawList();
    // Above the grid: the links, then two drawers, closed until opened: Update (the update card) and Filter (search; every board's games or one's; only those set up; a series,
    // or Other: the games in none of those)
    {
        const ImVec2 start = ImGui::GetCursorScreenPos();
        float line_x = 0, line_y = 0;
        // (`caret`: -1 none; 0 up, 1 down: a sort's direction, after its name; `notice`: pink attention highlight)
        const auto pill = [&](const char* id, const std::string& label, bool on, int caret = -1, bool notice = false) {
            const float caret_room = caret >= 0 ? px(16) : 0;
            const ImVec2 size = ui::text_size(label.c_str(), Font::Semibold, ui::size::kDetail) + ImVec2(px(26) + caret_room, px(14));
            if (line_x > 0 && line_x + size.x > width) {
                line_x = 0;
                line_y += px(42);
            }
            const ImVec2 at = start + ImVec2(line_x, line_y);
            ImGui::SetCursorScreenPos(at);
            const bool pressed = ImGui::InvisibleButton(id, size, ImGuiButtonFlags_EnableNav);
            const bool hovered = ImGui::IsItemHovered();
            const ImU32 fill = notice ? (hovered ? ui::mix(ui::notice_color(), IM_COL32(255, 255, 255, 255), 0.14f) : ui::notice_color())
                                      : on ? p.accent : hovered ? p.control_hover : p.control;
            const ImU32 ink = notice ? ui::notice_ink() : on ? p.primary_text : p.text;
            list->AddRectFilled(at, at + size, fill, size.y / 2);
            if (ImGui::IsItemFocused() && ui::focus_shown()) {
                list->AddRect(at - ImVec2(px(3), px(3)), at + size + ImVec2(px(3), px(3)), notice ? ui::notice_color() : p.accent, size.y / 2 + px(3), px(2));
            }
            if (hovered) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            }
            ImGui::SetCursorScreenPos(at + ImVec2(px(13), px(7)));
            ui::text(label.c_str(), Font::Semibold, ui::size::kDetail, ink);
            if (caret >= 0) {
                ui::chevron(at + ImVec2(size.x - px(13) - px(4), size.y / 2), px(8), ink, caret == 1);
            }
            line_x += size.x + px(8);
            return pressed;
        };
        const auto newline = [&] {
            line_x = 0;
            line_y += px(42);
        };
        const auto heading = [&](const char* label) {
            if (line_x > 0) {
                newline();
            }
            ImGui::SetCursorScreenPos(start + ImVec2(0, line_y + px(9)));
            ui::text(label, Font::Semibold, ui::size::kSmall, p.secondary);
            line_x = px(78);
        };
        // A drawer's header: its name and a chevron (down while closed, up while open); `lit`: in the accent colour
        // (a new version; a filter on while the drawer is closed)
        // (the drawers' headers side by side on one line: `drawer_x` along it)
        float drawer_x = 0;
        const auto drawer = [&](const char* id, const char* label, bool& open, bool lit) {
            const ImVec2 text = ui::text_size(label, Font::Semibold, ui::size::kDetail);
            const ImVec2 size(text.x + px(40), px(28));
            const ImVec2 at = start + ImVec2(drawer_x, line_y);
            ImGui::SetCursorScreenPos(at);
            if (ImGui::InvisibleButton(id, size, ImGuiButtonFlags_EnableNav)) {
                open = !open;
            }
            const bool hovered = ImGui::IsItemHovered();
            list->AddRectFilled(at, at + size, hovered ? p.control_hover : p.control, px(8));
            if (ImGui::IsItemFocused() && ui::focus_shown()) {
                list->AddRect(at - ImVec2(px(3), px(3)), at + size + ImVec2(px(3), px(3)), p.accent, px(11), px(2));
            }
            if (hovered) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            }
            const ImU32 ink = lit ? p.accent : p.text;
            ImGui::SetCursorScreenPos(at + ImVec2(px(12), (size.y - text.y) / 2));
            ui::text(label, Font::Semibold, ui::size::kDetail, ink);
            ui::chevron(at + ImVec2(size.x - px(16), size.y / 2), px(8), ink, !open);
            drawer_x += size.x + px(8);
        };
#ifdef LAUNCHER_UPDATE_REPO
        drawer("##update-drawer", Tr("Update"), update_open_, update_news());
#endif
        const bool filtering = library_search_[0] != 0 || !library_series_.empty() || !library_developer_.empty() || !hardware_chosen().empty() || !orientation_chosen().empty() || library_mods_ || library_favorites_;
        drawer("##filter-drawer", Tr("Filter & Sort"), filter_open_, filtering && !filter_open_);
        line_y += px(28 + 10);
#ifdef LAUNCHER_UPDATE_REPO
        if (update_open_) {
            ImGui::SetCursorScreenPos(start + ImVec2(0, line_y));
            const float top = ImGui::GetCursorScreenPos().y;
            update_card(std::min(width, px(kContentMaxWidth)), true, true, false);  // (the drawer's name is its title)
            line_y += ImGui::GetCursorScreenPos().y - top - px(14);
        }
#endif
        if (filter_open_) {
            // The search (by name or series; Esc empties it)
            ImGui::SetCursorScreenPos(start + ImVec2(0, line_y));
            const float box = std::min(px(300), width * 0.45f);
            ImGui::PushID("##library-search");
            ui::search_box("##search", library_search_, sizeof library_search_, "Search games", box / ui::scale());
            ImGui::PopID();
            line_x = box + px(12);
            // (every filter off and the search emptied; the sort and Versions as tiles, which hide nothing, stay;
            // placed first beside the search box and highlighted in the notice pink so it is easy to spot)
            if (pill("##reset", Tr("Reset filters"), false, -1, true)) {
                library_search_[0] = 0;
                library_series_.clear();
                library_developer_.clear();
                library_mods_ = false;
                library_favorites_ = false;
                prefs_.set("games", "hardware", "");
                prefs_.set("games", "orientation", "");
                prefs_.set("games", "installed_only", "0");
                forget_filters();
                prefs_.save();
                group_order();
            }
            if (!titled().empty()) {
                const bool only = installed_only();
                if (pill("##mine", Tr("Only installed games"), only)) {
                    prefs_.set("games", "installed_only", only ? "0" : "1");
                    forget_filters();
                    prefs_.save();
                }
            }
            // (with mods in the collection: only the games that have one; with versions or mods: a tile for each of them,
            // as the sidebar's rows are, instead of each folded into its game's tile)
            bool any_mod = false, any_other = false;
            for (size_t which = 0; which < slots_.size(); which++) {
                if (slots_[which]->has_program() && mod_base(which) != std::string::npos) {
                    any_other = true;
                    any_mod = any_mod || !slots_[which]->version;
                }
            }
            // (Favorites: the games starred in their panes, there being any)
            if (!prefs_.get("games", "favorites").empty() || library_favorites_) {
                if (pill("##favorites", Tr("Favorites"), library_favorites_)) {
                    library_favorites_ = !library_favorites_;
                }
            }
            if (any_mod && pill("##mods", Tr("Has mods"), library_mods_)) {
                library_mods_ = !library_mods_;
            }
            if (!any_mod) {
                library_mods_ = false;
            }
            if (any_other) {
                const bool tiles = !fold_versions();
                if (pill("##tiles", Tr("Versions as tiles"), tiles)) {
                    prefs_.set("games", "versions_as_tiles", tiles ? "" : "1");
                    prefs_.save();
                }
            }
            // Hardware: a pill for each arcade board, where the games name more than one
            if (const std::vector<std::string> boards = hardwares(); !boards.empty()) {
                const std::string now = hardware_chosen();
                const auto choose = [&](const std::string& board) {
                    prefs_.set("games", "hardware", board);
                    forget_filters();
                    prefs_.save();
                    group_order();
                };
                heading("HARDWARE");
                if (pill("##all", Tr("All"), now.empty())) {
                    choose("");
                }
                for (size_t i = 0; i < boards.size(); i++) {
                    ImGui::PushID(static_cast<int>(i));
                    if (pill("##board", boards[i], now == boards[i])) {
                        choose(boards[i]);
                    }
                    ImGui::PopID();
                }
            }
            // Screen: Tate or Yoko games only, where the games have both
            if (const std::vector<std::string> ways = orientations(); !ways.empty()) {
                const std::string now = orientation_chosen();
                const auto choose = [&](const std::string& way) {
                    prefs_.set("games", "orientation", way);
                    forget_filters();
                    prefs_.save();
                    group_order();
                };
                heading("SCREEN");
                if (pill("##all-screens", Tr("All"), now.empty())) {
                    choose("");
                }
                for (size_t i = 0; i < ways.size(); i++) {
                    ImGui::PushID(static_cast<int>(100 + i));
                    if (pill("##screen", Tr(ways[i].c_str()), now == ways[i])) {
                        choose(ways[i]);
                    }
                    ImGui::PopID();
                }
            }
            // Series: a pill for each one two or more games share, one at a time, and Other for the rest
            std::vector<std::string> serieses;
            std::map<std::string, int> in_series;
            for (size_t which : order_) {
                const Slot& one = *slots_[which];
                if (!one.has_program() || mod_base(which) != std::string::npos) {
                    continue;
                }
                if (!one.series.empty() && in_series[one.series]++ == 0) {
                    serieses.push_back(one.series);
                }
            }
            serieses.erase(std::remove_if(serieses.begin(), serieses.end(), [&](const std::string& name) { return in_series[name] < 2; }), serieses.end());
            listed_series_ = serieses;
            if (library_series_ != kOtherSeries && std::find(serieses.begin(), serieses.end(), library_series_) == serieses.end()) {
                library_series_.clear();
            }
            if (serieses.size() >= 2) {
                heading("SERIES");
                if (pill("##all-series", Tr("All"), library_series_.empty())) {
                    library_series_.clear();
                }
                for (size_t i = 0; i < serieses.size(); i++) {
                    ImGui::PushID(static_cast<int>(i));
                    if (pill("##series", serieses[i], library_series_ == serieses[i])) {
                        library_series_ = serieses[i];
                    }
                    ImGui::PopID();
                }
                if (pill("##other-series", Tr("Other"), library_series_ == kOtherSeries)) {
                    library_series_ = kOtherSeries;
                }
            } else if (library_series_ == kOtherSeries) {
                library_series_.clear();
            }
            // Developer: a pill for each one two or more games are by, one at a time, and Other for the rest
            {
                std::vector<std::string> made;
                for (size_t which : order_) {
                    if (slots_[which]->has_program() && mod_base(which) == std::string::npos) {
                        made.push_back(slots_[which]->developer);
                    }
                }
                const recomp::developers::Pills makers = recomp::developers::PillsFor(made);
                listed_developers_ = makers.names;
                if (library_developer_ == kOtherSeries ? !makers.other
                                                       : std::find(makers.names.begin(), makers.names.end(), library_developer_) == makers.names.end()) {
                    library_developer_.clear();
                }
                if (!makers.names.empty()) {
                    heading("DEVELOPER");
                    if (pill("##all-developers", Tr("All"), library_developer_.empty())) {
                        library_developer_.clear();
                    }
                    for (size_t i = 0; i < makers.names.size(); i++) {
                        ImGui::PushID(static_cast<int>(i));
                        if (pill("##developer", makers.names[i], library_developer_ == makers.names[i])) {
                            library_developer_ = makers.names[i];
                        }
                        ImGui::PopID();
                    }
                    if (makers.other && pill("##other-developers", Tr("Other"), library_developer_ == kOtherSeries)) {
                        library_developer_ = kOtherSeries;
                    }
                }
            }
            // Sort: the collection's order (each series together), by name, by when last played;
            // the chosen one pressed again goes the other way (its caret: up ascending, down descending)
            static const char* const kSorts[][2] = {{"", "Series"}, {"name", "Name"}, {"played", "Last played"}, {"released", "Date released"}, {"added", "Date added"}};
            const std::string sort = library_sort_by();
            const bool down = library_sort_down();
            heading("SORT");
            for (const auto& one : kSorts) {
                ImGui::PushID(one[0]);
                const bool chosen = sort == one[0];
                if (pill("##sort", Tr(one[1]), chosen, *one[0] ? (chosen ? (down ? 1 : 0) : -1) : -1)) {
                    // (another sort: its own first way, Last played and Date added the latest first; the same: the other way)
                    const bool now_down = chosen ? !down : std::string(one[0]) == "played" || std::string(one[0]) == "added";
                    prefs_.set("games", "library_sort", one[0]);
                    prefs_.set("games", "library_sort_down", now_down ? "1" : "0");
                    prefs_.save();
                }
                ImGui::PopID();
            }
            // Pictures: what a game's tile shows: its last screen, its title where the port makes the games' titles
            // (Collection::title_picture), or its cover (covers.h), on a tall tile
            if (collection_) {
                std::string pictures = pictures_choice();
                if (pictures == "title" && !collection_->title_picture) {
                    pictures.clear();
                }
                heading("PICTURES");
                static const char* const kPictures[][2] = {{"", "Last screen"}, {"title", "Title screen"}, {"cover", "Cover"}};
                for (const auto& one : kPictures) {
                    if (std::string(one[0]) == "title" && !collection_->title_picture) {
                        continue;
                    }
                    ImGui::PushID(one[0]);
                    if (pill("##pictures", Tr(one[1]), pictures == one[0]) && pictures != one[0]) {
                        prefs_.set("games", "pictures", one[0]);
                        prefs_.save();
                        for (auto& picture : pictures_) {
                            picture.second.looked = 0;  // (looked for again now)
                        }
                    }
                    ImGui::PopID();
                }
            }
            // Card size: the games' tiles extra small, small (as they always were), medium or large ([games] card_size)
            {
                static const char* const kSizes[][2] = {{"xsmall", "Extra small"}, {"", "Small"}, {"medium", "Medium"}, {"large", "Large"}};
                const std::string size = prefs_.get("games", "card_size");
                heading("CARD SIZE");
                for (const auto& one : kSizes) {
                    ImGui::PushID(one[0]);
                    if (pill("##card-size", Tr(one[1]), size == one[0]) && size != one[0]) {
                        prefs_.set("games", "card_size", one[0]);
                        prefs_.save();
                    }
                    ImGui::PopID();
                }
            }
            line_y += px(48);
        }
        ImGui::SetCursorScreenPos(ImVec2(start.x, start.y + line_y + px(6)));
    }
    // Games appear immediately while any uncached ROM sets finish checking in the background.
    const bool any_checking = std::any_of(slots_.begin(), slots_.end(), [](const auto& one) { return one->checking.load(); });
    if (any_checking) {
        ui::gap(6);
        const ImVec2 at = ImGui::GetCursorScreenPos();
        ui::spinner(at + ImVec2(px(8), px(8)), px(6.5f), p.accent);
        ImGui::SetCursorScreenPos(at + ImVec2(px(24), 0));
        ui::text(Tr("Checking games…"), Font::Regular, ui::size::kDetail, p.secondary);
        ui::gap(6);
    }
    // (no game set up yet: the way to find them, over every game the collection has, dimmed, so a new player sees
    // what is in it; each tile's pane has its own Choose ROM set…)
    if (collection_ && !any_checking && titled().empty()) {
        ui::gap(8);
        find_card(std::min(width, px(kContentMaxWidth)));
        ui::gap(16);
    }
    // (each game, then its versions and mods: folded into its tile (a game whose own set is not shown is there for
    // theirs), or each a tile of its own after it)
    const bool fold = fold_versions();
    if (fold && picked_game_ < slots_.size() && mod_base(picked_game_) != std::string::npos) {
        // (one chosen elsewhere, as its page's Back to the Library: its game's tile, with it chosen there)
        const size_t base = mod_base(picked_game_);
        if (tile_choice(base) != picked_game_) {
            prefs_.set("games", "version." + slots_[base]->id, slots_[picked_game_]->id);
            prefs_.save();
        }
        picked_game_ = base;
    }
    std::vector<size_t> games;
    for (size_t which : order_) {
        if (mod_base(which) != std::string::npos) {
            continue;
        }
        const std::vector<size_t> others = mods_in_library(which);
        if (fold) {
            if (shown(which) || !others.empty()) {
                games.push_back(which);
            }
        } else if (shown(which)) {
            games.push_back(which);
            for (size_t mod : others) {
                if (std::find(games.begin(), games.end(), mod) == games.end()) {
                    games.push_back(mod);
                }
            }
        }
    }
    if (games.empty()) {
        if (!any_checking) {
            find_card(width);
        }
        return;
    }
    // (the series, or Other, the developer, Has mods, and what is typed: the games that are all of them; a folded tile is kept for
    // a version or mod of its that the search finds, which its tile then plays)
    search_choice_.clear();
    {
        std::string search = library_search_;
        std::transform(search.begin(), search.end(), search.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        const auto lower = [](std::string text) {
            std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return text;
        };
        const auto found = [&](size_t which) {
            const Slot& one = *slots_[which];
            const size_t base = mod_base(which);
            const std::string base_name = base == std::string::npos ? std::string() : slots_[base]->name;
            return search.empty() || lower(one.name).find(search) != std::string::npos || lower(one.series).find(search) != std::string::npos ||
                   lower(base_name).find(search) != std::string::npos || lower(one.id).find(search) != std::string::npos ||
                   lower(one.mod_author).find(search) != std::string::npos || lower(one.developer).find(search) != std::string::npos;
        };
        const auto has_mod = [&](size_t which) {
            const std::vector<size_t> others = mods_in_library(which);
            return std::any_of(others.begin(), others.end(), [&](size_t one) { return !slots_[one]->version; });
        };
        games.erase(std::remove_if(games.begin(), games.end(),
                                   [&](size_t which) {
                                       const Slot& one = *slots_[which];
                                       const bool listed = std::find(listed_series_.begin(), listed_series_.end(), one.series) != listed_series_.end();
                                       if (library_series_ == kOtherSeries ? listed : !library_series_.empty() && one.series != library_series_) {
                                           return true;
                                       }
                                       if (!library_developer_.empty()) {
                                           const std::vector<std::string> made = recomp::developers::Split(one.developer);
                                           const bool by_listed = std::any_of(made.begin(), made.end(), [&](const std::string& name) {
                                               return library_developer_ == kOtherSeries
                                                          ? std::find(listed_developers_.begin(), listed_developers_.end(), name) != listed_developers_.end()
                                                          : name == library_developer_;
                                           });
                                           if (by_listed == (library_developer_ == kOtherSeries)) {
                                               return true;
                                           }
                                       }
                                       const size_t base = mod_base(which);
                                       if (library_mods_ && (base == std::string::npos ? !has_mod(which) : one.version)) {
                                           return true;
                                       }
                                       if (library_favorites_ && !favorite(which)) {
                                           return true;
                                       }
                                       if (found(which)) {
                                           return false;
                                       }
                                       if (fold) {
                                           for (size_t other : mods_in_library(which)) {
                                               if (found(other)) {
                                                   search_choice_[one.id] = slots_[other]->id;
                                                   return false;
                                               }
                                           }
                                       }
                                       return true;
                                   }),
                    games.end());
        if (games.empty()) {
            ui::gap(8);
            ui::text("No game matches. Clear the search or the filters above.", Font::Regular, ui::size::kBody, p.secondary);
            return;
        }
    }
    library_sort(games);
    if (picked_game_ >= slots_.size() || std::find(games.begin(), games.end(), picked_game_) == games.end()) {
        picked_game_ = games.front();
    }
    // The grid and the pane side by side, each scrolling by itself; in a narrow, upright window the pane over the
    // grid. (A phone held sideways is narrow and short: the pane over the grid there took all the room and pushed the
    // grid off the screen, the first game the only one to be had. Sideways it is beside, and over the grid the pane
    // takes at most half the height.)
    const ImVec2 screen = ImGui::GetMainViewport()->Size;
    const float avail = std::max(px(160), ImGui::GetContentRegionAvail().y - px(8));
    const bool beside = width >= px(820) || screen.x >= screen.y * 1.3f;
    const float pane = beside ? std::round(std::min(px(380), width * 0.34f)) : width;
    const float grid = beside ? width - pane - px(20) : width;
    const float pane_h = beside ? avail : std::round(std::min(px(300), (avail - px(16)) * 0.5f));
    const ImVec2 top = ImGui::GetCursorScreenPos();
    if (!beside) {
        ImGui::BeginChild("##pane", ImVec2(pane, pane_h), ImGuiChildFlags_NavFlattened);
        library_pane(fold ? tile_choice(picked_game_) : picked_game_, pane, pane_h);
        ImGui::EndChild();
        ImGui::SetCursorScreenPos(ImVec2(top.x, top.y + pane_h + px(16)));
    }
    ImGui::BeginChild("##grid", ImVec2(grid, beside ? avail : avail - pane_h - px(16)), ImGuiChildFlags_NavFlattened);
    {
        const float gap = px(14);
        // (the narrowest a tile may be: Small, as tiles always were, then Medium and Large ([games] card_size); a Large tile
        // fills a column alone where two would not fit. Extra small: many to a row, for a short screen (a phone held
        // sideways, where covers' tall tiles showed a row or two at a time); only the name and how it stands under it.)
        const std::string card_size = prefs_.get("games", "card_size");
        const bool tiny = card_size == "xsmall";
        // (with Pictures > Cover, tall tiles: a cover's 2:3, narrower so as many show)
        const bool covers = cover_pictures();
        float least = covers ? (card_size == "large" ? px(300) : card_size == "medium" ? px(220) : tiny ? px(96) : px(160))
                             : (card_size == "large" ? px(440) : card_size == "medium" ? px(320) : tiny ? px(150) : px(230));
        if (tiny) {
            // (and narrower still where two rows would not fit the grid's height, as on a short screen)
            const float grid_h = beside ? avail : avail - pane_h - px(16);
            const float two_rows = (grid_h - px(8) - gap) / 2 - px(50);
            least = std::min(least, std::max(px(64), std::floor(two_rows / (covers ? 1.5f : 0.58f))));
        }
        const int columns = std::max(tiny ? 3 : card_size.empty() ? 2 : 1, static_cast<int>((grid - px(12) + gap) / (least + gap)));
        const float tile_w = std::floor((grid - px(12) - gap * (columns - 1)) / columns);
        const float picture_h = std::round(tile_w * (covers ? 1.5f : 0.58f));
        // (under the picture: its name, its series, how it stands; Extra small: its name smaller, and how it stands)
        const float name_size = tiny ? 14.0f : 18.0f;
        const float tile_h = picture_h + (tiny ? px(50) : px(78));
        const ImVec2 origin = ImGui::GetCursorScreenPos() + ImVec2(px(4), px(4));
        const float grid_top = ImGui::GetWindowPos().y;
        const float grid_bottom = grid_top + ImGui::GetWindowHeight();
        ImDrawList* draw = ImGui::GetWindowDrawList();
        for (size_t k = 0; k < games.size(); k++) {
            const size_t which = games[k];
            const int col = static_cast<int>(k) % columns, row_at = static_cast<int>(k) / columns;
            const ImVec2 at = origin + ImVec2(col * (tile_w + gap), row_at * (tile_h + gap));
            const bool visible = at.y + tile_h >= grid_top && at.y <= grid_bottom;
            ImGui::SetCursorScreenPos(at);
            ImGui::PushID(static_cast<int>(which));
            ImGui::PushStyleColor(ImGuiCol_NavCursor, IM_COL32(0, 0, 0, 0));  // (the one ring is ours, drawn below)
            ImGui::SetNextItemAllowOverlap();  // (the favourite's star is a button over it)
            const bool pressed = ImGui::InvisibleButton("##tile", ImVec2(tile_w, tile_h), ImGuiButtonFlags_EnableNav);
            const bool by_nav = pressed && ImGui::GetCurrentContext()->NavActivateId == ImGui::GetItemID();
            ImGui::PopStyleColor();
            if (focus_tile_ && picked_game_ == which) {
                ui::focus_item();  // (Back from the pane: onto the tile it shows)
                ImGui::ScrollToItem();
                focus_tile_ = false;
            }
            const bool hovered = ImGui::IsItemHovered();
            const bool focused = ImGui::IsItemFocused() && ui::focus_shown();
            if (focused && picked_game_ != which) {
                picked_game_ = which;  // (the ring on it chooses it: the pane follows)
            }
            if (by_nav) {
                picked_game_ = which;  // (a gamepad's A, or Enter: into the pane, onto Play, for the game's switches too)
                focus_pane_ = true;
            }
            if (!visible) {
                ImGui::PopID();
                // Preload covers one row outside the viewport without emitting clipped geometry.
                if (at.y + tile_h >= grid_top - tile_h && at.y <= grid_bottom + tile_h) {
                    int pw = 0, ph = 0;
                    tile_picture(fold ? tile_choice(which) : which, pw, ph);
                }
                continue;
            }
            // (`which` the tile's game; `chosen` what it plays: the game, or the version or mod chosen in its pane)
            const size_t chosen = fold ? tile_choice(which) : which;
            const Slot& game = *slots_[which];
            Slot& one = *slots_[chosen];
            FileCheck file;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                file = one.file;
            }
            const bool usable = !one.checking && !one.file_path.empty() && file.usable();
            if (pressed && !by_nav) {
                if (picked_game_ == which && usable && !one.game.running()) {
                    play(chosen);  // (a second press on the one chosen plays it)
                } else {
                    picked_game_ = which;
                }
            }
            if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && usable && !one.game.running()) {
                play(chosen);
            }
            // (the star at the picture's top right: a press makes the game a favourite, or no longer one; the mouse's
            // only, a gamepad has the pane's)
            // (on a pixel's middle: the disc and the star's lines spread evenly round it)
            // (Extra small: a smaller disc, nearer the corner, less of a small cover under it)
            const float star_in = tiny ? px(15) : px(20);
            const ImVec2 star_centre(std::round(at.x + tile_w - star_in) + 0.5f, std::round(at.y + star_in) + 0.5f);
            ImGui::SetCursorScreenPos(star_centre - ImVec2(px(16), px(16)));
            const bool star_pressed = ImGui::InvisibleButton("##star", ImVec2(px(32), px(32)));
            const bool star_hovered = ImGui::IsItemHovered();
            if (star_pressed) {
                set_favorite(which, !favorite(which));
            }
            if (star_hovered) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            }
            ImGui::PopID();
            const bool picked = picked_game_ == which;
            draw->AddRectFilled(at, at + ImVec2(tile_w, tile_h), hovered ? p.control : p.surface, px(12));
            // (its picture, or its name on a plain ground)
            int pw = 0, ph = 0;
            SDL_Texture* texture = tile_picture(chosen, pw, ph);
            const ImVec2 pic_min = at, pic_max = at + ImVec2(tile_w, picture_h);
            if (texture && pw > 0 && ph > 0) {
                // (cut to the tile's shape, from the middle; a title's: whole, over that, blurred and dimmed)
                const Picture& picture = pictures_[slots_[chosen]->id];
                const bool title = picture.whole || picture.wide;
                const ImTextureRef image(static_cast<ImTextureID>(reinterpret_cast<intptr_t>(texture)));
                const float want = tile_w / picture_h, have = static_cast<float>(pw) / static_cast<float>(ph);
                ImVec2 uv0(0, 0), uv1(1, 1);
                if (have > want) {
                    const float keep = want / have;
                    uv0.x = (1 - keep) / 2;
                    uv1.x = 1 - uv0.x;
                } else {
                    const float keep = have / want;
                    uv0.y = (1 - keep) / 2;
                    uv1.y = 1 - uv0.y;
                }
                const ImU32 tint = usable ? IM_COL32_WHITE : IM_COL32(255, 255, 255, 110);
                const ImTextureRef ground(static_cast<ImTextureID>(reinterpret_cast<intptr_t>(picture.behind ? picture.behind : texture)));
                draw->AddImageRounded(ground, pic_min, pic_max, uv0, uv1, title ? IM_COL32(110, 110, 110, usable ? 255 : 110) : tint, px(12),
                                      ImDrawFlags_RoundCornersTop);
                if (title) {
                    const float scale = std::min(tile_w / static_cast<float>(pw), picture_h / static_cast<float>(ph));
                    const ImVec2 size(std::round(pw * scale), std::round(ph * scale));
                    const ImVec2 from(at.x + std::round((tile_w - size.x) / 2), at.y + std::round((picture_h - size.y) / 2));
                    const bool whole = size.y >= picture_h - px(12);  // (as tall as the tile: its corners at the tile's)
                    draw->AddImageRounded(image, from, from + size, ImVec2(0, 0), ImVec2(1, 1), tint, whole && size.x >= tile_w - px(12) ? px(12) : 0,
                                          ImDrawFlags_RoundCornersTop);
                }
            } else {
                // (a ground of its own colour, from its name, and the name large on it)
                unsigned hash = 2166136261u;
                for (char c : game.id) {
                    hash = (hash ^ static_cast<unsigned char>(c)) * 16777619u;
                }
                const ImVec4 tint = ImColor::HSV(static_cast<float>(hash % 360) / 360.0f, 0.32f, usable ? 0.24f : 0.15f);
                draw->AddRectFilled(pic_min, pic_max, ImGui::ColorConvertFloat4ToU32(tint), px(12), ImDrawFlags_RoundCornersTop);
            }
            // (a pill: a label on a dark, see-through ground with round ends, as the picture's tags; its width returned)
            const auto pill = [&](ImVec2 where, const char* label, ImU32 ink) {
                const ImVec2 size = ui::text_size(label, Font::Semibold, ui::size::kSmall) + ImVec2(px(14), px(6));
                draw->AddRectFilled(where, where + size, IM_COL32(8, 10, 14, 200), size.y / 2);
                ImGui::SetCursorScreenPos(where + ImVec2(px(7), px(3)));
                ui::text(label, Font::Semibold, ui::size::kSmall, ink);
                return size.x;
            };
            {
                // (the favourite's star, on a dark disc: filled for a favourite, an outline to make one)
                const bool on = favorite(which);
                draw->AddCircleFilled(star_centre, tiny ? px(11) : px(14), IM_COL32(8, 10, 14, star_hovered ? 230 : 200));
                ui::star(draw, star_centre, tiny ? px(7) : px(9),
                          on ? IM_COL32(255, 200, 60, 255) : IM_COL32(255, 255, 255, star_hovered ? 230 : 140), on);
            }
            if (!one.hardware.empty()) {
                const ImVec2 tag = ui::text_size(one.hardware.c_str(), Font::Semibold, ui::size::kSmall) + ImVec2(px(12), px(6));
                const ImVec2 tag_at = pic_max - tag - ImVec2(px(8), px(8));
                draw->AddRectFilled(tag_at, tag_at + tag, IM_COL32(8, 10, 14, 200), px(6));
                ImGui::SetCursorScreenPos(tag_at + ImVec2(px(6), px(3)));
                ui::text(one.hardware.c_str(), Font::Semibold, ui::size::kSmall, p.secondary);
            }
            // (how it stands, at the tile's foot, when there is more to say than that it is ready: playing, being
            // checked, no ROM set, or the version or mod it starts)
            const std::string status = one.game.running() ? std::string(Tr("Playing…"))
                                       : one.checking     ? std::string(Tr("Checking…"))
                                       : !usable          ? std::string(Tr("No ROM set"))
                                       : fold && chosen != which ? short_name(chosen)
                                       : mod_base(which) != std::string::npos
                                           ? TrFormat(one.version ? "Version of {}" : "Mod of {}", {slots_[mod_base(which)]->name})
                                           : std::string();
            // (a folded tile's versions and mods at the picture's top left, each a badge of its own)
            if (fold) {
                int versions = 0, mods = 0;
                for (size_t other : mods_in_library(which)) {
                    (slots_[other]->version ? versions : mods)++;
                }
                float x = px(8);
                if (tiny && versions + mods > 0) {
                    // (Extra small: one short badge, clear of the star)
                    pill(pic_min + ImVec2(x, px(8)), ("+" + std::to_string(versions + mods)).c_str(), p.text);
                } else if (versions > 0) {
                    const std::string label = versions == 1 ? std::string(Tr("+1 version")) : TrFormat("+{} versions", {std::to_string(versions)});
                    x += pill(pic_min + ImVec2(x, px(8)), label.c_str(), p.text) + px(6);
                }
                if (mods > 0 && !tiny) {
                    const std::string label = mods == 1 ? std::string(Tr("+1 mod")) : TrFormat("+{} mods", {std::to_string(mods)});
                    pill(pic_min + ImVec2(x, px(8)), label.c_str(), p.text);
                }
            }
            // Under the picture: its name, its series, and how it stands
            float y = picture_h + px(10);
            const float side = tiny ? px(7) : px(12);  // (the words' margin each side)
            ImGui::SetCursorScreenPos(at + ImVec2(side, y));
            ui::text(ui::fit_end(game.name, Font::Semibold, name_size, tile_w - 2 * side).c_str(), Font::Semibold, name_size,
                     usable ? p.text : p.secondary);
            y += ui::text_size("A", Font::Semibold, name_size).y + px(tiny ? 2 : 6);
            if (!one.series.empty() && !tiny) {
                ImGui::SetCursorScreenPos(at + ImVec2(px(12), y));
                const std::string series = TrFormat("Series: {}", {one.series});
                ui::text(ui::fit_end(series, Font::Regular, ui::size::kDetail, tile_w - px(24)).c_str(), Font::Regular, ui::size::kDetail,
                         usable ? p.secondary : p.tertiary);
                y += px(22);
            }
            if (!status.empty()) {
                ImGui::SetCursorScreenPos(at + ImVec2(side, y));
                ui::text(ui::fit_end(status, Font::Regular, ui::size::kDetail, tile_w - 2 * side).c_str(), Font::Regular, ui::size::kDetail,
                         usable ? p.secondary : p.tertiary);
            }
            if (picked) {
                draw->AddRect(at - ImVec2(px(2), px(2)), at + ImVec2(tile_w, tile_h) + ImVec2(px(2), px(2)), p.accent, px(14), px(3));
            } else if (focused) {
                draw->AddRect(at - ImVec2(px(2), px(2)), at + ImVec2(tile_w, tile_h) + ImVec2(px(2), px(2)), p.accent_soft, px(14), px(2));
            }
        }
        focus_tile_ = false;  // (its tile not in the grid now: no ring to move)
        const int rows = static_cast<int>((games.size() + columns - 1) / columns);
        ImGui::SetCursorScreenPos(origin + ImVec2(0, rows * (tile_h + gap)));
        ImGui::Dummy(ImVec2(1, px(8)));
    }
    ImGui::EndChild();
    if (beside) {
        ImGui::SetCursorScreenPos(ImVec2(top.x + grid + px(20), top.y));
        ImGui::BeginChild("##pane", ImVec2(pane, avail), ImGuiChildFlags_NavFlattened);
        library_pane(fold ? tile_choice(picked_game_) : picked_game_, pane, avail);
        ImGui::EndChild();
    }
}
