// gt5_passcard.h - [passcard] GT5_HUD_OVERTAKE: when the player overtakes a car, its maker and name for a few seconds.
// Here: when a change of places counts as an overtake (Rule, no game needed: linux/test_passcard.cpp) and the makers' names.
// The game's side is gt5_passcard.cpp, the drawing gt5_menu_ui.cpp.
#pragma once

#include <stdint.h>
#include <string.h>

typedef struct Gt5PassCard {
    char maker[32], name[128];     // UTF-8; "" = not known
    int32_t place;                 // the player's place after it, 1-based
    float alpha;                   // 0..1: it comes and goes softly
} Gt5PassCard;

#ifdef __cplusplus
extern "C" {
#endif
int gt5_passcard_found(void);                    // 1: this executable has all it needs (Asia 2.01 doesn't)
int gt5_passcard_read(Gt5PassCard* out);         // 1: a card is up now (any thread)
int gt5_passcard_beyond_latin(void);             // 1: a name of this race has letters outside the menu's own font
// gt5_telemetry.cpp, at every update of the player's car: the race order (order[0] = the leader's entry), the player's entry,
// each entry's distance from the player in metres (< 0 not known) and its car's number (0 not known)
int gt5_passcard_wanted(void);
void gt5_passcard_update(double t, const int* order, int n, int me, const float* away_m, const uint64_t* car);
#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
namespace passcard {

enum { MAX = 64 };
const double kAhead = 3.0;     // the car was ahead this long before it can be overtaken (places that change back and forth don't count)
const double kBehind = 0.7;    // and stays behind this long
const double kAgain = 10.0;    // the same car isn't shown again sooner
const double kGap = 2.0;       // no update for longer (a pause, another race): from the start
const float kNear = 60.0f;     // metres when it falls behind: one that is in the pits or off the road far away wasn't overtaken here

struct Rule {
    struct One { double ahead, behind, shown; bool ready, near_; } e[MAX];
    int n = 0, me = -1;
    double last = 0.0;

    void reset(int count, int mine)
    {
        n = count; me = mine;
        for (One& o : e) o = One{-1.0, -1.0, -1e9, false, false};
    }
    // The entry the player has overtaken now, or -1. One a call: two at once come one after the other.
    int feed(double t, const int* order, int count, int mine, const float* away_m)
    {
        if (count < 1 || count > MAX || mine < 0 || mine >= count) return -1;
        if (count != n || mine != me || t < last || t - last > kGap) reset(count, mine);
        last = t;
        bool ahead[MAX] = {}, seen[MAX] = {};
        bool before = true;
        for (int i = 0; i < count; i++) {
            const int k = order[i];
            if (k < 0 || k >= count || seen[k]) return -1;          // not an order: nothing is taken from it
            seen[k] = true;
            if (k == mine) before = false;
            else ahead[k] = before;
        }
        int hit = -1;
        for (int k = 0; k < count; k++) {
            if (k == mine) continue;
            One& o = e[k];
            if (ahead[k]) {
                o.behind = -1.0;
                if (o.ahead < 0.0) o.ahead = t;
                if (t - o.ahead >= kAhead) o.ready = true;
                continue;
            }
            if (!o.ready) { o.ahead = -1.0; continue; }
            if (o.behind < 0.0) { o.behind = t; o.near_ = !away_m || away_m[k] < 0.0f || away_m[k] <= kNear; }
            if (t - o.behind < kBehind || hit >= 0) continue;
            o.ready = false;
            o.ahead = -1.0;
            if (!o.near_ || t - o.shown < kAgain) continue;
            o.shown = t;
            hit = k;
        }
        return hit;
    }
};

// The makers by the game's own numbers (its list of tuners, the same in all five releases:
// wip_v0102\deck1221\w50\passcard_static.py), written as people write them. "" none.
inline const char* maker_name(int id)
{
    static const char* const k[] = {
        "", "", "Acura", "Alfa Romeo", "Aston Martin", "Audi", "BMW", "Chevrolet", "Chrysler", "Citro\xC3\xABn", "Daihatsu", "Dodge", "Fiat",
        "Ford", "Gillet", "Honda", "Hyundai", "Jaguar", "Lancia", "Lister", "Lotus", "Mazda", "Mercedes-Benz", "MG", "Mine's", "Mitsubishi",
        "Mugen", "Nismo", "Nissan", "Opel", "Pagani", "Panoz", "Peugeot", "Polyphony Digital", "Renault", "RUF", "Shelby", "Spoon", "Subaru",
        "Suzuki", "Tickford", "Tommykaira", "TOM'S", "Toyota", "TVR", "Vauxhall", "Volkswagen", "ASL", "Dome", "Infiniti", "Lexus", "MINI",
        "Pontiac", "Spyker", "Cadillac", "Plymouth", "Isuzu", "Autobianchi", "Ginetta", "Amuse", "Saleen", "Vemac", "Jay Leno", "Buick",
        "Callaway", "DMC", "Eagle", "Mercury", "Triumph", "Volvo", "Hommell", "Jensen", "Marcos", "Scion", "Blitz", "Cizeta", "HKS",
        "Pescarolo", "FPV", "Opera Performance", "Caterham", "AC", "Bentley", "SEAT", "Land Rover", "Holden", "Alpine", "RE Amemiya", "Nike",
        "Toyota Modellista", "Trial", "Ford", "TRD", "Chaparral", "HPA Motorsports", "Auto Union", "Proto", "Yamaha", "Kawasaki", "Aprilia",
        "MV Agusta", "Yoshimura", "Moriwaki", "Buell", "Ducati", "Honda", "YSP Presto", "Trick Star", "Yoshimura Suzuki", "Moriwaki Motul",
        "Ferrari", "Art Morrison", "Lamborghini", "Bugatti", "Renault Sport", "HEP", "Maserati", "McLaren", "AEM", "Tesla Motors"};
    return id >= 0 && id < (int)(sizeof k / sizeof k[0]) ? k[id] : "";
}

// Letters the menu's own font may not have (it has Latin): any character from U+0250 on.
inline bool beyond_latin(const char* s)
{
    for (; *s; s++)
        if ((unsigned char)*s >= 0xC9u) return true;
    return false;
}

}  // namespace passcard
#endif
