// The look of the menu: the style of Vice City FPV, which comes from LeonidaFPV by DeraFPV (GPL-3.0), in pink and cyan.
// ViceHook draws it, with the pictures and the Saira letters of the folder ui (make_ui.py). An older ViceHook has no own
// fonts: then the letters are those of Windows. Places are on a screen of 1920 x 1080.

enum Ink { MEDIUM, SEMIBOLD, BOLD, SYMBOL };
constexpr uint32_t kWhite = 0xFFFFFFFF, kPink = 0xFF3D8BFF, kAmber = 0xFFB020FF, kGold = 0xFFD34DFF;
constexpr uint32_t faint(float a) { return 0xFFFFFF00u | static_cast<uint32_t>(a * 255 + 0.5f); }
constexpr float kMenuX = 240, kPanelY = 302, kLeftX = 292, kLeftW = 580, kPaneX = 969, kPaneW = 655, kRowStep = 58;

static struct { int font[3] = {-1, -1, -1}; int row = -1, rowOn = -1, pill = -1, dot = -1, panel = -1, tabs = -1, tabsOne = -1, tabOn = -1, key = -1, field = -1, cardTop = -1, cardEnd = -1, bar = -1; } g_ui;
static void loadUi() {
    const fs::path dir = g_dir / L"ui";
    const auto picture = [&](const wchar_t* name) {
        std::error_code e;
        return fs::exists(dir / name, e) ? vhTexture((dir / name).u8string().c_str()) : -1;
    };
    g_ui.row = picture(L"row.png"), g_ui.rowOn = picture(L"row_on.png"), g_ui.pill = picture(L"pill.png"), g_ui.dot = picture(L"dot.png");
    g_ui.panel = picture(L"panel.png"), g_ui.tabs = picture(L"tabs.png"), g_ui.tabsOne = picture(L"tabs_one.png"), g_ui.tabOn = picture(L"tab_on.png");
    g_ui.key = picture(L"key.png"), g_ui.field = picture(L"field.png");
    g_ui.cardTop = picture(L"card_top.png"), g_ui.cardEnd = picture(L"card_end.png"), g_ui.bar = picture(L"bar.png");
    static const struct { const wchar_t* file; int weight; } fonts[] = {{L"SairaCondensed-Medium.ttf", 500}, {L"SairaCondensed-SemiBold.ttf", 600}, {L"SairaCondensed-Bold.ttf", 700}};
    for (int i = 0; i < 3; i++) {
        std::error_code e;
        g_ui.font[i] = vhFont && vhTextFont && vhWidthFont && fs::exists(dir / fonts[i].file, e) ? vhFont((dir / fonts[i].file).u8string().c_str(), fonts[i].weight, FALSE) : -1;
    }
    logf("menu: pictures %s, fonts %d %d %d", g_ui.panel >= 0 ? "loaded" : "missing", g_ui.font[0], g_ui.font[1], g_ui.font[2]);
}

// From the places above to parts of the window. Boxes go to whole pixels, so that their edges stay sharp.
static struct {
    float w = 1920, h = 1080, k = 1, ox = 0, oy = 0;  // the size of the window, the scale, and where the screen of 1920 x 1080 starts
    float fade = 1;                                    // 0 to 1, for all that is drawn
    void measure() {
        RECT c{};
        GetClientRect(GetForegroundWindow(), &c);
        const bool ok = c.right >= 320 && c.bottom >= 200;
        w = ok ? static_cast<float>(c.right) : 1920, h = ok ? static_cast<float>(c.bottom) : 1080;
        k = std::min(h / 1080, w / 1536);  // a screen narrower than 16:9 has less room at the sides
        ox = (w - 1920 * k) / 2, oy = (h - 1080 * k) / 2, fade = 1;
    }
    float px(float x) const { return ox + x * k; }
    float py(float y) const { return oy + y * k; }
} g_view;
static uint32_t faded(uint32_t color) { return (color & 0xFFFFFF00u) | static_cast<uint32_t>(static_cast<float>(color & 0xFF) * g_view.fade + 0.5f); }
static void uiBox(float x, float y, float w, float h, uint32_t color, int picture = -1) {
    const float l = std::round(g_view.px(x)), t = std::round(g_view.py(y)), r = std::max(l + 1, std::round(g_view.px(x + w))), b = std::max(t + 1, std::round(g_view.py(y + h)));
    if (picture >= 0) vhImage(picture, l / g_view.w, t / g_view.h, (r - l) / g_view.w, (b - t) / g_view.h, g_view.fade);
    else vhRect(l / g_view.w, t / g_view.h, (r - l) / g_view.w, (b - t) / g_view.h, faded(color));
}

constexpr float kSystem = 0.82f;  // the letters of Windows are wider and taller than Saira Condensed
static float uiWide(Ink ink, float size, const std::string& t) {
    if (t.empty()) return 0;
    const int font = ink == SYMBOL ? -1 : g_ui.font[ink];
    const float part = size * g_view.k / g_view.h;
    static std::unordered_map<std::string, float> known;  // ViceHook makes a new layout for each question
    if (known.size() > 3000) known.clear();
    const std::string key = std::to_string(font) + ' ' + std::to_string(part) + ' ' + std::to_string(g_view.w) + ' ' + t;
    if (const auto f = known.find(key); f != known.end()) return f->second;
    const float w = font >= 0 ? vhWidthFont(t.c_str(), part, font) : vhWidth ? vhWidth(t.c_str(), part * kSystem) : 0;
    if (w <= 0) return static_cast<float>(t.size()) * size * 0.5f;  // an estimate. Not kept: ViceHook can answer later
    return known[key] = w * g_view.w / g_view.k;
}
// MID is the middle of the capital letters. Text wider than MOST gets smaller, then shorter. Returns its width.
static float uiText(Ink ink, float x, float mid, float size, int align, uint32_t color, std::string t, float most = 0) {
    float w = uiWide(ink, size, t);
    for (const float least = size * 0.75f; most > 0 && w > most && size > least; w = uiWide(ink, size, t)) size -= 1;
    if (most > 0 && w > most) {
        while (t.size() > 1 && uiWide(ink, size, t + "...") > most) t.pop_back();
        while (!t.empty() && t.back() == ' ') t.pop_back();
        t += "...", w = uiWide(ink, size, t);
    }
    if (t.empty()) return 0;
    const int font = ink == SYMBOL ? -1 : g_ui.font[ink];
    const float real = font >= 0 ? size : size * kSystem, top = mid - real * (font >= 0 ? 0.791f : 0.729f);  // from the top of the line to the middle of a capital
    const float px = g_view.px(x) / g_view.w, py = g_view.py(top) / g_view.h, part = real * g_view.k / g_view.h;
    if (font >= 0) vhTextFont(t.c_str(), px, py, part, faded(color), align, font);
    else vhText(t.c_str(), px, py, part, faded(color), align);
    return w;
}
static std::string upper(std::string t) {
    for (char& c : t)
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
    return t;
}
static std::vector<std::string> uiWrap(Ink ink, float size, float most, const std::string& t) {
    std::vector<std::string> lines;
    std::string line;
    for (size_t at = 0; at < t.size();) {
        const size_t end = std::min(t.find(' ', at), t.size());
        const std::string word = t.substr(at, end - at);
        at = end + 1;
        if (word.empty()) continue;
        if (!line.empty() && uiWide(ink, size, line + " " + word) > most) lines.push_back(line), line.clear();
        line += (line.empty() ? "" : " ") + word;
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}

// What a page shows. buildPage() fills it from the state of the menu, and drawMenu() draws it.
struct MenuRow {
    enum Kind { ACTION, OPENS, CHOICE } kind;
    std::string label, value;
    bool star = false;
};
struct MenuPage {
    std::string heading, about, note;       // about: at the bottom left. note: in place of rows
    bool warn = false, edit = false;
    std::vector<MenuRow> rows;
    int sel = -1, top = 0, count = 0;       // sel counts from the first row on the page
    std::string title, sub, by, text;       // the right side
    int picture = -1;
    std::vector<std::pair<std::string, std::string>> facts;
    std::vector<std::string> steps;
    std::vector<std::pair<std::string, std::string>> hints;  // the key and what it does. "ESC|BACKSPACE": two keys for the same
};

static const char* const kTabNames[T_COUNT] = {"STORY", "SIDE", "MISSED", "FAVORITES", "SETTINGS", "ABOUT"};
constexpr float kTabWide[T_COUNT] = {78, 55, 94, 130, 115, 82};  // in Saira, size 34: tabs.png is made for these
static const std::vector<std::string> kSaveRules = {"Save by hand first, in a new slot. A replay uses your autosave slot.",
    "Never save by hand during a replay. That save gets the old story of the replay, and the mod cannot repair it.",
    "Load your manual save when you are done. Only this brings your real story back."};
static std::string some(size_t n, const char* one) { return std::to_string(n) + " " + one + (n == 1 ? "" : "s"); }

// The recap and the picture. Only for a finished mission, so it spoils nothing.
static void addRecap(MenuPage& p, const Row& r) {
    if (r.tab == T_MISSED) return void(p.text = "You did not finish this mission yet, so its recap stays hidden.");
    const std::string id = recapId(r.id);
    p.picture = tileOf(id);
    const auto d = g_details.find(id);
    p.text = d != g_details.end() ? d->second : "No recap for this mission.";
}
static std::string partOf(const Stages& s, int i) { return ", part " + std::to_string(i + 1) + " of " + std::to_string(s.list.size()); }

static MenuPage buildPage() {
    MenuPage p;
    const std::string ok = g_padUsed ? "A" : "ENTER", back = g_padUsed ? "B" : "ESC|BACKSPACE", tabs = g_padUsed ? "LB RB" : "Q E";
    const auto isFav = [](const std::string& id, uint32_t stage) { return favoriteIndex(g_favorites, id, stage) >= 0; };
    const auto window = [&](int sel, int top, int count, int page) { p.sel = sel - top, p.top = top, p.count = count; return std::min(top + page, count); };
    switch (g_level) {
        case L_CHAPTERS: {
            const int count = static_cast<int>(g_chapters.size());
            if (!count) {
                p.note = g_tab == T_MISSED ? "No missed side mission from a chapter that is over." : g_tab == T_SIDE ? "No finished side mission found in this save." : "No finished mission found in this save.";
                p.hints = {{tabs, "TABS"}, {back, "CLOSE"}};
                break;
            }
            const int end = window(g_chapterSel, scrollTop(0, g_chapterSel, kPage), count, kPage);
            for (int i = p.top; i < end; i++) p.rows.push_back({MenuRow::OPENS, "Chapter " + std::to_string(g_chapters[i]), some(countRows(g_chapters[i]), "mission")});
            const int chapter = g_chapters[g_chapterSel], n = countRows(chapter);
            p.title = "Chapter " + std::to_string(chapter);
            p.sub = some(n, g_tab == T_MISSED ? "missed side mission" : g_tab == T_SIDE ? "finished side mission" : "finished mission");
            int shown = 0;
            for (const Row& r : g_all)
                if (r.tab == g_tab && r.chapter == chapter && (n <= 8 || shown < 7)) shown++, p.facts.push_back({std::to_string(shown), r.title});
            if (n > shown) p.facts.push_back({"", "and " + std::to_string(n - shown) + " more"});
            p.about = g_tab == T_MISSED ? "Side missions from chapters that are over." : "Finished missions only. The mod copies your saves before each replay.";
            p.hints = {{ok, "OPEN"}, {tabs, "TABS"}, {back, "CLOSE"}};
            break;
        }
        case L_MISSIONS: {
            const int count = static_cast<int>(g_rows.size()), end = window(g_sel, g_top, count, kSubPage);
            for (int i = g_top; i < end; i++) p.rows.push_back({MenuRow::OPENS, g_rows[i].title, i == g_sel ? std::to_string(i + 1) + " of " + std::to_string(count) : ""});
            const Row& r = g_rows[g_sel];
            p.heading = p.sub = "Chapter " + std::to_string(r.chapter);
            p.title = r.title;
            addRecap(p, r);
            p.about = r.tab == T_MISSED ? "It does not count as finished in your real save." : "Play it from the beginning or from a part.";
            p.hints = {{ok, "SELECT"}, {tabs, "TABS"}, {back, "CHAPTERS"}};
            break;
        }
        case L_PARTS: {
            const Row& r = g_rows[g_sel];
            const int count = static_cast<int>(g_parts.list.size()) + 1, end = window(g_partSel, g_partTop, count, kSubPage);
            for (int i = g_partTop; i < end; i++)
                p.rows.push_back({MenuRow::OPENS, i ? std::to_string(i) + ". " + stageLabel(g_parts, i - 1) : "From the beginning", "", isFav(r.id, i ? g_parts.list[i - 1].hash : 0)});
            p.heading = r.title;
            p.title = g_partSel ? stageLabel(g_parts, g_partSel - 1) : "From the beginning";
            p.sub = r.title + (g_partSel ? partOf(g_parts, g_partSel - 1) : ", " + some(g_parts.list.size(), "part"));
            p.picture = tileOf(recapId(r.id));
            p.facts = {{"Favorite", p.rows[p.sel].star ? "Yes" : "No"}};
            p.text = g_partSel ? "The mission starts as usual. Then it jumps to this part." : "The whole mission.";
            p.about = g_partSel && !g_padUsed ? "Left or Right: add it to your favorites, or remove it. R: give it your own name." : "Left or Right: add it to your favorites, or remove it.";
            p.hints = {{ok, "SELECT"}, {"< >", "FAVORITE"}};
            if (g_partSel && !g_padUsed) p.hints.push_back({"R", "NAME"});
            p.hints.push_back({back, "BACK"});
            break;
        }
        case L_MOMENTS: {
            const int count = static_cast<int>(g_moments.list.size());
            if (g_sel >= count) break;
            const int end = window(g_sel, g_top, count, kSubPage);
            for (int i = g_top; i < end; i++) p.rows.push_back({MenuRow::ACTION, std::to_string(i + 1) + ". " + stageLabel(g_moments, i), g_moments.list[i].hash == g_stageNow ? "Now" : "", isFav(g_now.id, g_moments.list[i].hash)});
            p.heading = g_now.title;
            p.title = stageLabel(g_moments, g_sel);
            p.sub = g_now.title + partOf(g_moments, g_sel);
            if (const std::string now = stageText(); !now.empty()) p.facts = {{"You play now", now}};
            p.steps = {"Never save by hand during the replay.", "Load your manual save when you are done."};
            p.about = "A wrong car or wrong clothes? One part earlier is often right.";
            p.hints = {{ok, "GO HERE"}, {"< >", "FAVORITE"}};
            if (!g_padUsed) p.hints.push_back({"R", "NAME"});
            p.hints.push_back({back, "CLOSE"});
            break;
        }
        case L_FAVS: {
            const int count = static_cast<int>(g_favRows.size());
            if (!count) {
                p.note = g_favorites.empty() ? "No favorite moments yet. Open a mission, select a part, and press Left or Right." : "Your favorites are from missions that are not finished in this save.";
                p.hints = {{tabs, "TABS"}, {back, "CLOSE"}};
                break;
            }
            const int end = window(g_favSel, g_favTop, count, kPage);
            for (int i = g_favTop; i < end; i++) p.rows.push_back({g_favAsk && i == g_favSel ? MenuRow::ACTION : MenuRow::OPENS, g_favRows[i].label, g_favAsk && i == g_favSel ? "Remove it?" : "", true});
            const FavRow& f = g_favRows[g_favSel];
            const Stages* s = f.stage ? stagesWith(f.row.id, f.stage) : nullptr;
            const int i = s ? stageIndex(*s, f.stage) : -1;
            p.title = i >= 0 ? stageLabel(*s, i) : f.row.title;
            p.sub = f.row.title + (i >= 0 ? partOf(*s, i) : "") + ", chapter " + std::to_string(f.row.chapter);
            addRecap(p, f.row);
            p.warn = g_favAsk;
            p.about = g_favAsk ? "Remove this favorite?" : "Left or Right: take it off the list. The menu asks you first.";
            if (g_favAsk) p.hints = {{ok, "YES, REMOVE IT"}, {back, "NO, KEEP IT"}};
            else p.hints = {{ok, "OPEN"}, {"< >", "REMOVE"}, {tabs, "TABS"}, {back, "CLOSE"}};
            break;
        }
        case L_SETTINGS: {
            p.rows.push_back({MenuRow::CHOICE, "Replay text", kCornerNames[g_corner]});
            if (!g_names.empty()) p.rows.push_back({MenuRow::ACTION, "Send scene names", unsentNames() ? std::to_string(unsentNames()) + " new" : "all sent"});
            p.rows.push_back({MenuRow::ACTION, "Update scene names", g_updateRow});
            p.sel = std::min(g_setSel, updateRow()), p.count = settingRows();
            p.title = p.rows[p.sel].label;
            p.hints = {{ok, "SELECT"}, {tabs, "TABS"}, {back, "CLOSE"}};
            if (!p.sel) {
                p.sub = "During a replay";
                p.text = "The small REPLAY MODE text shows the mission, the part and the rules for your saves. Choose its corner, or hide it.";
                p.hints.insert(p.hints.begin() + 1, {"< >", "CHANGE"});
            } else {
                const bool update = p.sel == updateRow();
                p.facts = {{"Your own names", std::to_string(g_names.size())}, {"Not sent yet", std::to_string(unsentNames())}};
                p.sub = update ? "From all players" : "For all players";
                p.text = update ? "Gets the newest names for parts from GitHub. If one of your own names would change, you see both and choose."
                                : "Opens a form in your browser with the names that you gave to parts. You read it there, and then you press Create. The mod sends nothing by itself.";
            }
            break;
        }
        case L_ABOUT:
            p.rows = {{MenuRow::ACTION, "Protect your saves", ""}, {MenuRow::OPENS, "Videos and help", ""}, {MenuRow::ACTION, "Credits and licenses", ""}};
            p.sel = g_aboutSel, p.count = kAboutRows;
            p.title = p.rows[g_aboutSel].label;
            p.about = "F5" + (g_padBits ? " or " + g_padText : "") + ": open and close this menu.";
            if (g_aboutSel == 0) p.sub = "Read this before your first replay", p.steps = kSaveRules;
            else if (g_aboutSel == 1) p.sub = "On the internet", p.text = "Opens the page of this mod in your browser. It has the manual, the videos and the place to report a problem.", p.hints = {{ok, "OPEN"}};
            else {
                p.title = "Mission & Moments Replay", p.sub = "GPL-3.0, free and open source", p.by = "By: Wozman (bwcon)";
                p.facts = {{"Menu design", "DeraFPV, LeonidaFPV"}, {"Letters", "Saira, SIL OFL 1.1"}, {"ViceHook, mission list", "Ethan Aldrich"}};
                p.text = "The menu design is by DeraFPV, the creator of LeonidaFPV. This mod uses it with other colors. Thank you! The full list of credits is in THIRD_PARTY.md.";
            }
            p.hints.push_back({tabs, "TABS"}), p.hints.push_back({back, "CLOSE"});
            break;
        case L_CLASH: {
            const int count = static_cast<int>(g_clashes.size());
            const auto unsent = std::count_if(g_clashes.begin(), g_clashes.end(), [](const NameClash& c) { return !c.own.sent; });
            p.heading = "New scene names";
            p.rows = {{MenuRow::ACTION, "Keep my names, add the others", ""}, {MenuRow::ACTION, "Use all new names", "replaces " + std::to_string(count) + " of yours"}, {MenuRow::ACTION, "Only name parts without a name", ""}};
            p.sel = g_clashSel, p.count = TAKES;
            p.title = "Your name / new name";
            for (int i = g_clashTop; i < std::min(g_clashTop + kClashRows, count); i++) p.facts.push_back({g_clashes[i].own.name + (g_clashes[i].own.sent ? "" : " *"), g_clashes[i].shared});
            p.sub = count > kClashRows ? std::to_string(g_clashTop + 1) + " to " + std::to_string(std::min(g_clashTop + kClashRows, count)) + " of " + std::to_string(count) : some(count, "name");
            if (unsent) p.text = std::to_string(unsent) + (unsent == 1 ? " is" : " are") + " not sent yet (*). To share, go back and send first.";
            p.about = count == 1 ? "1 of your names is different in the new list." : std::to_string(count) + " of your names are different in the new list.";
            p.hints = {{ok, "CHOOSE"}, {back, "CHANGE NOTHING"}};
            if (count > kClashRows) p.hints.insert(p.hints.begin() + 1, {"< >", "MORE NAMES"});
            break;
        }
        case L_NAME: {
            const Stages* s = scriptOf(g_edit.script);
            const int i = s ? stageIndex(*s, g_edit.stage) : -1;
            const StoryMission* m = s ? missionOf(*s) : nullptr;
            p.heading = "Name", p.edit = true;
            p.title = "A name for this part";
            p.sub = (m ? std::string(m->title) + ", part " : "Part ") + std::to_string(i + 1) + (i >= 0 && stageLabel(*s, i).rfind("Part ", 0) ? ": " + stageLabel(*s, i) : "");
            p.text = "Type a short name in your own words, for example \"Jet ski race\". Please do not copy text of the game. You see the name at once. To share it, choose \"Send scene names\" in the Settings tab.";
            p.about = "Empty: the old name.";
            p.hints = {{ok, "SAVE"}, {g_padUsed ? "B" : "ESC", "CANCEL"}};
            break;
        }
        case L_CONFIRM: {
            const Row& r = g_rows[g_sel];
            const std::string part = g_partSel ? stageLabel(g_parts, g_partSel - 1) : "";
            const auto rows = startRows();
            for (const StartRow s : rows) {
                if (s == S_START) p.rows.push_back({MenuRow::ACTION, "Start the replay", ""});
                if (s == S_METHOD) p.rows.push_back({canQuick(r) ? MenuRow::CHOICE : MenuRow::ACTION, "Method", g_useJump ? "Story jump" : "Quick"});
                if (s == S_PART) p.rows.push_back({MenuRow::OPENS, "Starts at", g_partSel ? part : "The beginning"});
                if (s == S_FAVORITE) {
                    const bool on = isFav(r.id, g_partSel ? g_parts.list[g_partSel - 1].hash : 0);
                    p.rows.push_back({MenuRow::CHOICE, "Favorite", on ? "Yes" : "No", on});
                }
            }
            p.sel = g_startSel, p.count = static_cast<int>(p.rows.size());
            p.heading = r.title;
            p.title = "Before you start";
            p.sub = r.title + (g_partSel ? ": " + part : "");
            p.steps = {"Your saves are backed up first.", "Save by hand before this: a replay uses the autosave slot.",
                       r.hasStart ? g_partSel ? "Start the mission as usual. Then it jumps to the part." : "You land near the mission start." : "Start place not known: you go there yourself.",
                       !g_useJump ? "Method: quick, without a story jump." :
                       r.tab != T_MISSED ? "Method: story jump. The story of this session changes." : "It does not count as finished in your real save.",
                       "Never save by hand during the replay.", "Load your manual save when you are done."};
            if (const std::string& needs = ruleOf(r.id).text; !needs.empty()) p.about = "Needs: " + needs, p.warn = true;
            const StartRow on = rows[g_startSel];
            p.hints = {{ok, on == S_START ? "START THE REPLAY" : on == S_PART ? "PARTS" : "CHANGE"}};
            if (on == S_FAVORITE) p.hints.push_back({"< >", "FAVORITE"});
            else if (canQuick(r)) p.hints.push_back({"< >", "METHOD"});
            p.hints.push_back({back, "BACK"});
        }
    }
    return p;
}

static void drawRow(const MenuRow& r, float y, bool on) {
    const float mid = y + 26, left = kLeftX + 22;
    float right = kLeftX + kLeftW - 22;
    const uint32_t color = on ? kWhite : faint(0.62f);
    if (r.kind != MenuRow::ACTION) right -= uiText(SEMIBOLD, right, mid, 30, 2, color, "\xE2\x80\xBA") + 10;
    if (!r.value.empty()) right -= uiText(SEMIBOLD, right, mid, 26, 2, color, upper(r.value), 330) + 10;
    if (r.star) right -= uiText(SYMBOL, right, mid, 26, 2, on ? kWhite : kGold, "\xE2\x98\x85") + 10;
    if (r.kind == MenuRow::CHOICE) right -= uiText(SEMIBOLD, right, mid, 30, 2, color, "\xE2\x80\xB9") + 10;
    uiText(SEMIBOLD, left, mid, 28, 0, kWhite, upper(r.label), right - 10 - left);
}

static void drawLeft(const MenuPage& p) {
    float y = kPanelY + 44;
    if (!p.heading.empty()) uiText(BOLD, kLeftX, y + 20, 38, 0, kWhite, upper(p.heading), kLeftW), y += kRowStep;
    if (p.edit) {
        uiBox(kLeftX, y, kLeftW, 60, 0x00000080, g_ui.field);
        const float w = uiText(SEMIBOLD, kLeftX + 20, y + 30, 30, 0, kWhite, g_edit.text, kLeftW - 50);
        if (GetTickCount64() % 1000 < 500) uiBox(kLeftX + 23 + w, y + 16, 2, 28, kWhite);
    }
    const auto note = uiWrap(MEDIUM, 28, kLeftW, p.note);
    for (size_t i = 0; i < note.size(); i++) uiText(MEDIUM, kLeftX, y + 20 + 36 * static_cast<float>(i), 28, 0, faint(0.8f), note[i]);
    const int n = static_cast<int>(p.rows.size());
    for (int i = 0; i < n; i++) uiBox(kLeftX, y + static_cast<float>(i) * kRowStep, kLeftW, 52, 0x120F14B8, g_ui.row);
    if (p.sel >= 0 && p.sel < n) {
        // The bright row glides to its new place in about 130 ms. On another page or after a scroll it is there at once.
        static float at = 0;
        static ULONGLONG before = 0;
        static std::string page;
        const ULONGLONG now = GetTickCount64();
        const std::string here = std::to_string(g_level) + ' ' + std::to_string(g_tab) + ' ' + std::to_string(p.top) + ' ' + p.heading;
        const float to = static_cast<float>(p.sel);
        if (here != page || now - before > 200) at = to;
        at += (to - at) * (1 - std::exp(-static_cast<float>(now - before) * 0.022f));
        if (std::fabs(to - at) < 0.01f) at = to;
        before = now, page = here;
        uiBox(kLeftX, y + at * kRowStep, kLeftW, 52, kPink, g_ui.rowOn);
    }
    for (int i = 0; i < n; i++) drawRow(p.rows[i], y + static_cast<float>(i) * kRowStep, i == p.sel);
    if (p.count > n && n) {  // there are more rows
        const float all = static_cast<float>(n) * kRowStep - 6, part = all * static_cast<float>(n) / static_cast<float>(p.count);
        uiBox(kLeftX + kLeftW + 12, y, 4, all, faint(0.1f));
        uiBox(kLeftX + kLeftW + 12, y + (all - part) * static_cast<float>(p.top) / static_cast<float>(p.count - n), 4, part, kPink);
    }
    const auto about = uiWrap(MEDIUM, 24, kLeftW, p.about);
    for (size_t i = 0; i < std::min<size_t>(about.size(), 2); i++) uiText(MEDIUM, kLeftX, kPanelY + 548 + 30 * static_cast<float>(i), 24, 0, p.warn ? kAmber : faint(0.7f), about[i]);
}

static void drawPane(const MenuPage& p) {
    const float bottom = kPanelY + 576;
    float y = kPanelY + 44;
    uiText(BOLD, kPaneX, y + 20, 44, 0, kWhite, upper(p.title), kPaneW);
    uiText(MEDIUM, kPaneX, y + 61, 24, 0, faint(0.62f), upper(p.sub), kPaneW);
    y += 92;
    if (!p.by.empty()) uiText(SEMIBOLD, kPaneX, y + 2, 24, 0, kPink, p.by, kPaneW), y += 30;
    auto text = uiWrap(MEDIUM, 25, kPaneW, p.text);
    if (text.size() > 9) text.resize(9), text.back() += "...";
    if (p.picture >= 0) {  // it takes the room that is left. The pictures are 2:1
        const float room = bottom - y - 14 - 50 * static_cast<float>(p.facts.size()) - 33 * static_cast<float>(text.size()), h = std::min(kPaneW / 2, room);
        if (h > 60) uiBox(kPaneX + (kPaneW - 2 * h) / 2, y, 2 * h, h, 0, p.picture), y += h + 6;
    }
    for (const auto& f : p.facts) {
        const float w = uiText(SEMIBOLD, kPaneX + kPaneW, y + 25, 28, 2, kWhite, upper(f.second), kPaneW * 0.62f);
        uiText(MEDIUM, kPaneX, y + 25, 25, 0, faint(0.62f), upper(f.first), kPaneW - w - 20);
        uiBox(kPaneX, y + 49, kPaneW, 1, faint(0.14f));
        y += 50;
    }
    if (!p.facts.empty() || p.picture >= 0) y += 8;
    for (size_t i = 0; i < p.steps.size(); i++) {
        uiBox(kPaneX, y, 34, 34, kPink, g_ui.dot);
        uiText(BOLD, kPaneX + 17, y + 17, 22, 1, kWhite, std::to_string(i + 1));
        for (const std::string& l : uiWrap(SEMIBOLD, 26, kPaneW - 50, p.steps[i])) uiText(SEMIBOLD, kPaneX + 50, y + 17, 26, 0, kWhite, l), y += 32;
        y += 14;
    }
    for (const std::string& l : text) uiText(MEDIUM, kPaneX, y + 16, 25, 0, faint(0.8f), l), y += 33;
}

static void drawMenu() {
    vhRect(0, 0, 1, 1, 0x0E0A108C);
    const std::string version = "VERSION " + std::string(kVersion);
    const float pill = kMenuX + uiText(BOLD, kMenuX, 162, 74, 0, kWhite, "MISSION & MOMENTS REPLAY", 800) + 22;
    uiBox(pill, 136, 112, 28, kPink, g_ui.pill);
    uiText(SEMIBOLD, pill + 56, 150, 20, 1, kWhite, "REPLAY MOD", 104);
    uiText(SEMIBOLD, pill, 179, 20, 0, faint(0.85f), version);

    const bool moments = g_level == L_MOMENTS || (g_level == L_NAME && g_edit.back == L_MOMENTS);  // a running replay has no other pages
    uiBox(kMenuX, kPanelY - 76, moments ? 244.0f : 914.0f, 76, 0x1C161E9E, moments ? g_ui.tabsOne : g_ui.tabs);
    float x = kMenuX + 12;
    for (int i = 0; i < (moments ? 1 : T_COUNT); i++) {
        const bool on = moments || i == g_tab;
        const float w = (moments ? 164 : kTabWide[i]) + 56;
        if (on) uiBox(x, kPanelY - 76, w, 76, 0xFF3D8B60, g_ui.tabOn);
        uiText(on ? BOLD : SEMIBOLD, x + w / 2, kPanelY - 39, 34, 1, on ? kWhite : faint(0.88f), moments ? "GO TO A PART" : kTabNames[i], w - 20);
        x += w;
    }
    uiBox(kMenuX, kPanelY, 1440, 620, 0x1C161ED9, g_ui.panel);
    uiBox(kMenuX + 680, kPanelY + 44, 1, 532, faint(0.14f));
    const MenuPage p = buildPage();
    drawLeft(p);
    drawPane(p);

    uiText(SEMIBOLD, kMenuX + 6, kPanelY + 658, 22, 0, faint(0.72f), "MISSION & MOMENTS REPLAY // " + version);
    float right = kMenuX + 1428;
    for (auto h = p.hints.rbegin(); h != p.hints.rend(); ++h) {
        right -= uiText(SEMIBOLD, right, kPanelY + 658, 26, 2, kWhite, h->second) + 14;
        for (std::string keys = h->first; !keys.empty();) {  // from the right: the last key first
            const size_t cut = keys.rfind('|');
            const std::string key = cut == std::string::npos ? keys : keys.substr(cut + 1);
            keys.resize(cut == std::string::npos ? 0 : cut);
            const float w = uiWide(SEMIBOLD, 20, key) + 24;
            uiBox(right - w, kPanelY + 638, w, 40, faint(0.24f), g_ui.key);
            uiText(SEMIBOLD, right - w / 2, kPanelY + 658, 20, 1, kWhite, key);
            right -= w + 8;
        }
        right -= 28;
    }
}

// A card for a message, as in Vice City FPV: dark glass, a bar in the color of its tone, and the text. Returns its height.
constexpr float kCardW = 520;
constexpr uint32_t kTeal = 0x4FD1C5FF;
static float cardHigh(size_t lines) { return 28 + 32 * static_cast<float>(lines); }
static void drawCard(float x, float y, const std::vector<std::string>& lines, Tone tone, bool title = false) {
    const float h = cardHigh(lines.size());
    if (g_ui.cardTop >= 0 && g_ui.cardEnd >= 0) {  // round corners at the top and at the end, and plain boxes between
        uiBox(x, y, kCardW, 14, 0, g_ui.cardTop);
        uiBox(x, y + 14, kCardW, h - 28, 0x1C161EE6);
        uiBox(x, y + 14, 1, h - 28, faint(0.14f)), uiBox(x + kCardW - 1, y + 14, 1, h - 28, faint(0.14f));
        uiBox(x, y + h - 14, kCardW, 14, 0, g_ui.cardEnd);
    } else uiBox(x, y, kCardW, h, 0x1C161EE6);
    uiBox(x + 14, y + 12, 6, h - 24, tone == WARN ? kAmber : tone == GOOD ? kTeal : kPink, tone == INFO ? g_ui.bar : -1);
    for (size_t i = 0; i < lines.size(); i++)
        uiText(title && !i ? BOLD : SEMIBOLD, x + 36, y + 14 + 32 * (static_cast<float>(i) + 0.5f), 26, 0, title && i ? faint(0.8f) : kWhite, lines[i], kCardW - 50);
}
// The height of all cards that are on the screen now, of all mods, or only of those above MINE. In lines of a 1080 screen.
static float cardsAbove(ULONGLONG now, const Message* mine = nullptr) {
    float sum = 0;
    for (int i = 0; i < kPlaces; i++) {
        const LONG64 since = g_places[i].since, my = mine ? static_cast<LONG64>(mine->since) : 0;
        if (g_places[i].until > static_cast<LONG64>(now) && (!mine || (i != mine->place && (since < my || (since == my && i < mine->place))))) sum += g_places[i].height;
    }
    return sum;
}
// At the top right, the older ones higher. A card slides in from the right, moves up when one above it goes, and fades out.
static void drawMessages() {
    const ULONGLONG now = GetTickCount64();
    static ULONGLONG before = 0;
    const float step = 1 - std::exp(-static_cast<float>(std::min<ULONGLONG>(now - before, 100)) * 0.022f);
    before = now;
    g_messages.erase(std::remove_if(g_messages.begin(), g_messages.end(), [&](const Message& m) { return m.until && now >= m.until; }), g_messages.end());
    if (g_messages.empty() || (vhWidth && vhWidth("A", 0.02f) <= 0)) return;  // no window of the game yet: the time of a card does not run
    const float oldX = g_view.ox, oldY = g_view.oy, line = g_view.k * 1080 / g_view.h;  // a line of this menu, in lines of a 1080 screen
    g_view.ox = g_view.w - 1920 * g_view.k, g_view.oy = 0;
    for (Message& m : g_messages) {
        const auto lines = uiWrap(SEMIBOLD, 26, kCardW - 64, m.text);
        if (!m.until) {
            m.since = now, m.until = now + m.shown;
            for (int i = 0; i < kPlaces && m.place < 0; i++) {
                const LONG64 old = g_places[i].until;
                if (old > static_cast<LONG64>(now) || InterlockedCompareExchange64(&g_places[i].until, static_cast<LONG64>(m.until), old) != old) continue;
                g_places[i].since = static_cast<LONG64>(now), g_places[i].height = (cardHigh(lines.size()) + 12) * line, m.place = i;
            }
        }
        const float to = 40 + cardsAbove(now, &m) / line;
        m.y = m.y < 0 ? to : m.y + (to - m.y) * step;
        const float rest = 1 - std::min(1.0f, static_cast<float>(now - m.since) / 250);
        g_view.fade = std::min(1 - rest, std::min(1.0f, static_cast<float>(m.until - now) / 300));
        drawCard(1920 - 40 - kCardW + rest * rest * rest * 36, m.y, lines, m.tone);
    }
    g_view.ox = oldX, g_view.oy = oldY, g_view.fade = 1;
}
// Stays as long as its reason: at the top in the middle, below the compass. With the open menu: above its title.
static void drawBanner(const std::string& title, const std::string& text, Tone tone) { drawCard(g_open ? kMenuX : 960 - kCardW / 2, g_open ? 14.0f : 84.0f, {title, text}, tone, true); }

// In a replay: some small, half clear lines with the same left edge, in the corner that the player chose.
static void drawStatus() {
    if (g_corner == HIDDEN) return;
    struct Line { std::string text; Ink ink; float size; uint32_t color; };
    const std::string stage = g_want ? "going to " + (stageIndex(g_moments, g_want) >= 0 ? stageLabel(g_moments, stageIndex(g_moments, g_want)) : std::string("the part")) : stageText();
    std::vector<Line> lines{{g_now.title + (stage.empty() ? "" : ": " + stage), SEMIBOLD, 20, faint(0.8f)}};
    // Without this line, it is not clear that the mission must start first.
    if (g_startStage && !g_played && !g_playing) lines.push_back({"Start it, then it jumps to " + g_startName, SEMIBOLD, 20, kPink});
    lines.push_back({g_finished ? "Finished: load your manual save" : "Do not save. Load your manual save after", MEDIUM, 18, g_finished ? kAmber : faint(0.5f)});
    if (const std::string start = startText(); !start.empty()) lines.push_back({start, MEDIUM, 18, faint(0.7f)});
    constexpr float step = 24, head = 30;
    float width = 130;
    for (const Line& l : lines) width = std::max(width, uiWide(l.ink, l.size, l.text));
    const float oldX = g_view.ox, oldY = g_view.oy;
    g_view.ox = g_view.oy = 0;
    const Place at = blockAt(g_corner, width * g_view.k / g_view.w, (head + step * static_cast<float>(lines.size())) * g_view.k / g_view.h);
    const float x = at.x * g_view.w / g_view.k;
    float y = at.y * g_view.h / g_view.k;
    // The cards must not cover the rule for the saves: it goes below them.
    if (const float cards = cardsAbove(GetTickCount64()); g_corner == TOP_RIGHT && cards > 0) y = std::max(y, (40 + cards) * g_view.h / 1080 / g_view.k);
    g_view.fade = 0.8f;
    uiBox(x, y, 96, 24, kPink, g_ui.pill);
    g_view.fade = 1;
    uiText(SEMIBOLD, x + 48, y + 12, 17, 1, kWhite, "REPLAY MODE", 86);
    if (GetTickCount64() % 1000 < 500) uiText(SYMBOL, x + 104, y + 12, 18, 0, 0xFF3030C0, "\xE2\x97\x8F");  // blinks like a recorder
    y += head;
    for (const Line& l : lines) uiText(l.ink, x, y + step / 2, l.size, 0, l.color, l.text), y += step;
    g_view.ox = oldX, g_view.oy = oldY;
}
