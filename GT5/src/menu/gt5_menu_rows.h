// gt5_menu_rows.h - the rows of the F1 menu: which are there now, what they say, what a press does. The list itself is
// GT5/config/settings.toml, through gt5_menu_list.h (made by scripts/settings_gen.py). Nothing here draws;
// GT5/linux/test_menu_rows.cpp runs it alone.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace gt5m {

enum { LANGS = 8 };                    // en, zh, es, pt-br, fr, it, de, ru
enum Place { P_GRAPHICS, P_CONTROLS, P_GAME, P_ALL, PLACES };
enum RowKind { K_TOGGLE, K_CHOICE, K_NUMBER, K_TEXT, K_ACTION };
enum RowSource { S_LIST, S_QUALITY, S_RESOLUTIONS, S_RATES, S_MONITORS, S_LANGUAGES, S_CONTROLLERS, S_LOOKS, S_HUD };

struct ListValue { const char* value; const char* name[LANGS]; const char* when; const char* sets; bool hidden; };
struct ListRow {
    const char* id;
    const char* key;                   // "": the row stands for several (its values' sets), or does something
    Place place;
    int group;                         // k_group_name, for P_ALL
    RowKind kind;
    RowSource source;
    bool live;
    const char* name[LANGS];
    const char* when;
    bool (*found)();
    const char* on;
    const char* off;
    double min, max, step, shown;
    const char* unit;
    const ListValue* values;
    int n;
};

// What this PC and this game are (gt5_menu.cpp row_facts()).
struct RowFacts {
    struct Screen { int n = 0, w = 0, h = 0, hz = 0; bool main = false; };
    std::vector<Screen> screens;
    Screen here;                       // the one the game's window is on
    bool vulkan = false, windows = true;
    int made = 3;                      // the most pictures frame generation makes between two here (rsx_fg_most)
    std::string wheel, pad;            // the name of the one connected, "" = none
    bool sony = false;
    bool xbox = false;
    int card = 2;                      // the graphics card's class, 0 to 3 (gt5_auto.h)
    bool freecam = false, autopilot = false;
    std::string language = "en";       // the system's, as PS3_LANG names it
    std::string units;                 // the game's own now, "km/h, PS"; "" = not known
    std::vector<std::pair<std::string, std::string>> in_use;   // what nobody chose, as it is now (gt5_auto.cpp: a race may have taken it down)
    int own_lines = 0;                 // Resolution left alone: how many lines that gives now, 0 = the screen's
    std::vector<std::string> looks, tables, huds;   // the player's files
    int lang = 0;                      // the menu's language: a column of the names
};

struct RowPick {
    std::string name;
    std::vector<std::pair<std::string, std::string>> sets;   // what a choice of it writes
    std::vector<std::pair<std::string, std::string>> is;     // what has to stand for it to be the one in force ("a|b": either)
};
struct RowView {
    const ListRow* row = nullptr;
    std::string name, value;
    std::vector<RowPick> picks;        // K_CHOICE; K_TOGGLE: off, on
    int at = -1;                       // which is in force, -1 = none of them
    double number = 0.0;
    bool changed = false;              // the player chose it: row_reset takes that back
    bool restart = false;              // counts from the next start on
};

int         rows_count();
const ListRow* row_by_id(const char* id);
const char* group_name(int group, int lang);
const char* place_name(int place, int lang);
const char* word_custom(int lang);
// The rows that are there now, in the order of the list.
std::vector<RowView> rows_now(const RowFacts& f);
bool row_view(const ListRow& r, const RowFacts& f, RowView* out);   // false: it isn't there
// Left or right of what is shown: choices go round, numbers and sizes stop at their ends. -1: nothing there.
int  row_next(const RowView& v, int dir);
void row_pick(const RowView& v, int pick);
void row_reset(const RowView& v);
bool row_step_number(const RowView& v, int dir, int steps);         // true: it changed
std::string number_text(const ListRow& r, double v);

// gt5_menu.cpp: the free camera and the autopilot are on or off now, no settings.
void row_session(const char* key, bool on);

}  // namespace gt5m
