// gt5_engineer.h - the race engineer's head: what is worth saying, when, and the words. No game and no sound in here, so a small
// test program can drive whole races through it (GT5/linux/test_engineer.cpp). gt5_spotter.cpp gives it a look at the race twenty times a
// second and speaks what comes back; one voice says the spotter's calls and these.
//
// GT5_ENGINEER   "" = off, important = laps to go, fuel, tyres, place, finish; talkative = also lap times and the gaps to the cars around
//
// One sentence at a time, the most important first. None starts while the player brakes, within 0.8 s after, or (from the second lap on)
// where the last lap braked within the next three seconds of road; one that has waited 10 s only waits for the brakes. What has
// lost its worth by then is dropped.
//
// The gap to a car is a time: how long ago the car ahead was where the player's is now, or the player's where the car behind is now, from
// the way each has driven (20 places a second, the last 60 s). A place counts when it is near and was passed in the same direction: the other
// leg of a hairpin and a road that crosses don't. The lap counters rule out a car that is a lap apart.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

namespace gt5eng {

enum { MAX_CARS = 64, LANGS = 8 };
enum Level { OFF = 0, IMPORTANT = 1, TALKATIVE = 2 };

struct Car {
    bool ok = false;               // its place is known
    float pos[3] = {0, 0, 0};
    int lap = 0;
    uint32_t lap_ms = 0, last_ms = 0;
};

// One look at the race.
struct Look {
    double t = 0.0;                // seconds, a steady clock
    int lap = 0, laps_total = 0;   // 0: not over the line yet; 0: not a race by laps
    uint32_t lap_ms = 0, last_ms = 0, best_ms = 0;
    int position = 0;              // 0: not known
    bool finished = false;
    float speed = 0.0f, brake = 0.0f;
    float lap_m = -1.0f;           // metres into this lap; below 0: not known
    float fuel = 0.0f, fuel_cap = 0.0f;   // cap 0: this race uses none
    float wear[4] = {0, 0, 0, 0};  // front left, front right, rear left, rear right: 0 new, 1 worn out
    bool wear_ok = false;          // this race wears tyres
    int me = -1, ahead = -1, behind = -1, cars = 0;   // entries in car[]
    Car car[MAX_CARS];
};

enum Say {
    S_NONE = -1,
    S_END, S_FINAL, S_BOX, S_TYRES, S_FUEL, S_FUEL_END, S_POSITION, S_TOGO, S_BEST, S_LAP, S_GAP_AHEAD, S_GAP_BEHIND,   // the most important first
    S_COUNT
};

struct Line {
    int say = S_NONE;
    int n = 0;                     // place, laps of fuel, laps to go; tyres: 0 front, 1 rear, 2 all, +3 worn out; gaps: 1 shrinking, 2 growing, 0 neither
    uint32_t ms = 0;               // a lap time, a gap
};

// ---- the words ----------------------------------------------------------------------------------------------------------------------
// The menus' languages, in their order: en, zh, es, pt-br, fr, it, de, ru

inline std::string fmt(const char* f, int n) { char b[160]; snprintf(b, sizeof b, f, n); return b; }
inline std::string fmt(const char* f, const std::string& s) { char b[200]; snprintf(b, sizeof b, f, s.c_str()); return b; }

// Tenths of a second as the language writes them: 23.4, or 23,4.
inline std::string tenths(uint32_t t, int lang)
{
    char b[24];
    snprintf(b, sizeof b, "%u%c%u", t / 10, lang <= 1 ? '.' : ',', t % 10);
    return b;
}

inline std::string lap_time(uint32_t ms, int lang)
{
    const uint32_t t = (ms + 50) / 100, m = t / 600;
    const std::string s = tenths(t % 600, lang);
    if (!m) {
        static const char* const k[LANGS] = { "%s seconds", "%s秒", "%s segundos", "%s segundos", "%s secondes", "%s secondi", "%s Sekunden", "%s секунды" };
        return fmt(k[lang], s);
    }
    static const char* const one[LANGS] = { "1 minute ", "1分", "1 minuto ", "1 minuto e ", "1 minute ", "1 minuto e ", "1 Minute ", "1 минута " };
    static const char* const more[LANGS] = { "%d minutes ", "%d分", "%d minutos ", "%d minutos e ", "%d minutes ", "%d minuti e ", "%d Minuten ", "%d минуты " };
    std::string r = m == 1 ? one[lang] : fmt(lang == 7 && m >= 5 ? "%d минут " : more[lang], (int)m);
    r += s;
    if (lang == 1) r += "秒";
    return r;
}

inline std::string digits(uint32_t ms)
{
    char b[24];
    snprintf(b, sizeof b, "%u:%02u.%03u", ms / 60000, ms / 1000 % 60, ms % 1000);
    return b;
}

// read: for the eyes, a lap time in digits; else for the voice.
inline std::string text(const Line& l, int lang, bool read = false)
{
    if (lang < 0 || lang >= LANGS) lang = 0;
    static const char* const togo[LANGS] = { "%d laps to go.", "还剩%d圈。", "Quedan %d vueltas.", "Faltam %d voltas.", "Encore %d tours.", "Mancano %d giri.", "Noch %d Runden.", "Осталось %d круга." };
    static const char* const trend[4][LANGS] = {
        { " You are catching it.", "你在追近。", " Te acercas.", " Você está chegando.", " Tu te rapproches.", " Ti stai avvicinando.", " Du holst auf.", " Ты догоняешь." },
        { " It is getting away.", "差距在拉大。", " Se te escapa.", " Ele está fugindo.", " Elle s'échappe.", " Sta scappando.", " Es zieht davon.", " Она уходит." },
        { " It is catching you.", "后车在追近。", " Se te acerca.", " Ele está chegando.", " Elle se rapproche.", " Si sta avvicinando.", " Es holt auf.", " Она догоняет." },
        { " You are getting away.", "你在拉开差距。", " Te escapas.", " Você está abrindo.", " Tu t'échappes.", " Stai scappando.", " Du ziehst davon.", " Ты уходишь." },
    };
    static const char* const end[LANGS] = { "Finished. Position %d.", "完赛，第%d位。", "Meta. Posición %d.", "Chegada. Posição %d.", "Arrivée. Position %d.", "Traguardo. Posizione %d.", "Ziel. Position %d.", "Финиш. Позиция %d." };
    static const char* const last[LANGS] = { "Final lap.", "最后一圈。", "Última vuelta.", "Última volta.", "Dernier tour.", "Ultimo giro.", "Letzte Runde.", "Последний круг." };
    static const char* const box[LANGS] = { "Fuel for one lap. Box this lap.", "燃油只够一圈，本圈进站。", "Gasolina para una vuelta. Entra en boxes.", "Combustível para uma volta. Entre nos boxes.", "Carburant pour un tour. Rentre au stand.", "Carburante per un giro. Rientra ai box.", "Sprit für eine Runde. Diese Runde an die Box.", "Топлива на один круг. Заезжай в боксы." };
    static const char* const fuel[LANGS] = { "Fuel for %d laps.", "燃油还够%d圈。", "Gasolina para %d vueltas.", "Combustível para %d voltas.", "Carburant pour %d tours.", "Carburante per %d giri.", "Sprit für %d Runden.", "Топлива на %d круга." };
    static const char* const enough[LANGS] = { "Enough fuel to the end.", "燃油足够跑完比赛。", "Gasolina suficiente hasta el final.", "Combustível suficiente até o fim.", "Assez de carburant jusqu'à l'arrivée.", "Carburante sufficiente fino alla fine.", "Der Sprit reicht bis ins Ziel.", "Топлива хватит до финиша." };
    static const char* const tyres[6][LANGS] = {
        { "Front tyres half worn.", "前轮磨损过半。", "Neumáticos delanteros a la mitad.", "Pneus dianteiros pela metade.", "Pneus avant à moitié usés.", "Gomme anteriori a metà.", "Vorderreifen halb abgefahren.", "Передние шины изношены наполовину." },
        { "Rear tyres half worn.", "后轮磨损过半。", "Neumáticos traseros a la mitad.", "Pneus traseiros pela metade.", "Pneus arrière à moitié usés.", "Gomme posteriori a metà.", "Hinterreifen halb abgefahren.", "Задние шины изношены наполовину." },
        { "Tyres half worn.", "轮胎磨损过半。", "Neumáticos a la mitad.", "Pneus pela metade.", "Pneus à moitié usés.", "Gomme a metà.", "Reifen halb abgefahren.", "Шины изношены наполовину." },
        { "Front tyres worn out.", "前轮已磨尽。", "Neumáticos delanteros gastados.", "Pneus dianteiros gastos.", "Pneus avant usés.", "Gomme anteriori finite.", "Vorderreifen abgefahren.", "Передние шины изношены." },
        { "Rear tyres worn out.", "后轮已磨尽。", "Neumáticos traseros gastados.", "Pneus traseiros gastos.", "Pneus arrière usés.", "Gomme posteriori finite.", "Hinterreifen abgefahren.", "Задние шины изношены." },
        { "Tyres worn out.", "轮胎已磨尽。", "Neumáticos gastados.", "Pneus gastos.", "Pneus usés.", "Gomme finite.", "Reifen abgefahren.", "Шины изношены." },
    };
    static const char* const lead[LANGS] = { "You are in the lead.", "你现在领先。", "Vas en cabeza.", "Você está na liderança.", "Tu es en tête.", "Sei in testa.", "Du führst.", "Ты лидируешь." };
    static const char* const place[LANGS] = { "Position %d.", "第%d位。", "Posición %d.", "Posição %d.", "Position %d.", "Posizione %d.", "Position %d.", "Позиция %d." };
    static const char* const best[LANGS] = { "Best lap. %s.", "最快圈速，%s。", "Mejor vuelta: %s.", "Melhor volta: %s.", "Meilleur tour : %s.", "Giro migliore: %s.", "Beste Runde: %s.", "Лучший круг: %s." };
    static const char* const lap[LANGS] = { "Lap time %s.", "圈速%s。", "Vuelta en %s.", "Volta em %s.", "Tour en %s.", "Giro in %s.", "Rundenzeit %s.", "Время круга: %s." };
    static const char* const ahead[LANGS] = { "Car ahead, %s seconds.", "前车%s秒。", "Coche delante a %s segundos.", "Carro à frente a %s segundos.", "Voiture devant à %s secondes.", "Auto davanti a %s secondi.", "Auto vorn, %s Sekunden.", "Машина впереди: %s секунды." };
    static const char* const behind[LANGS] = { "Car behind, %s seconds.", "后车%s秒。", "Coche detrás a %s segundos.", "Carro atrás a %s segundos.", "Voiture derrière à %s secondes.", "Auto dietro a %s secondi.", "Auto hinten, %s Sekunden.", "Машина сзади: %s секунды." };
    switch (l.say) {
    case S_END: return fmt(end[lang], l.n);
    case S_FINAL: return last[lang];
    case S_BOX: return box[lang];
    case S_TYRES: return tyres[l.n < 0 || l.n > 5 ? 2 : l.n][lang];
    case S_FUEL: return fmt(lang == 7 && l.n >= 5 ? "Топлива на %d кругов." : fuel[lang], l.n);
    case S_FUEL_END: return enough[lang];
    case S_POSITION: return l.n == 1 ? std::string(lead[lang]) : fmt(place[lang], l.n);
    case S_TOGO: return fmt(lang == 7 && l.n >= 5 ? "Осталось %d кругов." : togo[lang], l.n);
    case S_BEST: return fmt(best[lang], read ? digits(l.ms) : lap_time(l.ms, lang));
    case S_LAP: return fmt(lap[lang], read ? digits(l.ms) : lap_time(l.ms, lang));
    case S_GAP_AHEAD: return fmt(ahead[lang], tenths((l.ms + 50) / 100, lang)) + (l.n == 1 || l.n == 2 ? trend[l.n - 1][lang] : "");
    case S_GAP_BEHIND: return fmt(behind[lang], tenths((l.ms + 50) / 100, lang)) + (l.n == 1 || l.n == 2 ? trend[l.n + 1][lang] : "");
    }
    return "";
}

// The spotter's calls in the same voice: 0 clear, 1 left, 2 right, 3 both.
inline const char* spotter_text(int call, int lang)
{
    static const char* const k[4][LANGS] = {
        { "Clear", "两侧无车", "Libre", "Livre", "C'est libre", "Libero", "Frei", "Чисто" },
        { "Car left", "左侧有车", "Coche a la izquierda", "Carro à esquerda", "Voiture à gauche", "Auto a sinistra", "Auto links", "Машина слева" },
        { "Car right", "右侧有车", "Coche a la derecha", "Carro à direita", "Voiture à droite", "Auto a destra", "Auto rechts", "Машина справа" },
        { "Three wide", "三车并排", "Tres en paralelo", "Três lado a lado", "Trois de front", "Tre affiancate", "Drei nebeneinander", "Трое в ряд" },
    };
    return k[call & 3][lang < 0 || lang >= LANGS ? 0 : lang];
}

// ---- the gaps -----------------------------------------------------------------------------------------------------------------------

class Trails {
public:
    void clear() { for (Trail& t : trail_) t.n = 0; }
    void add(double t, const Look& k)
    {
        for (int i = 0; i < k.cars && i < MAX_CARS; i++) {
            if (!k.car[i].ok) continue;
            Trail& r = trail_[i];
            if (r.at.empty()) r.at.resize(kKeep);
            if (r.n) {
                const Spot& l = r.at[(r.n - 1) % kKeep];
                const float x = k.car[i].pos[0] - l.p[0], y = k.car[i].pos[1] - l.p[1], z = k.car[i].pos[2] - l.p[2];
                const float d = x * x + y * y + z * z;
                if (d > 60.0f * 60.0f) r.n = 0;                 // put somewhere else: a new start
                else if (d < 1.0f) continue;                    // stands: the time it left counts, as each place is kept once
            }
            Spot& s = r.at[r.n++ % kKeep];
            s.t = t;
            memcpy(s.p, k.car[i].pos, sizeof s.p);
        }
    }
    // How long ago the car `led` was where `chaser` is now, seconds; below 0: not in the last minute.
    double gap(double now, const Look& k, int led, int chaser) const
    {
        if (led < 0 || chaser < 0 || led >= k.cars || chaser >= k.cars || !k.car[chaser].ok) return -1.0;
        const Trail &a = trail_[led], &b = trail_[chaser];
        float way[2];
        if (a.n < 2 || !heading(b, &way[0])) return -1.0;
        const float* p = k.car[chaser].pos;
        const long long first = a.n > kKeep ? a.n - kKeep : 0;
        double best = -1.0;
        float best_d = kNear * kNear;
        for (long long i = a.n - 1; i > first; i--) {           // the newest way first
            const Spot &e = a.at[i % kKeep], &s = a.at[(i - 1) % kKeep];
            const float dx = e.p[0] - s.p[0], dy = e.p[1] - s.p[1], l2 = dx * dx + dy * dy;
            if (l2 < 0.01f) continue;
            float u = ((p[0] - s.p[0]) * dx + (p[1] - s.p[1]) * dy) / l2;
            u = u < 0.0f ? 0.0f : u > 1.0f ? 1.0f : u;
            const float x = p[0] - s.p[0] - u * dx, y = p[1] - s.p[1] - u * dy, z = p[2] - s.p[2] - u * (e.p[2] - s.p[2]);
            const float d = x * x + y * y, along = (dx * way[0] + dy * way[1]) / sqrtf(l2);
            if (d < best_d && fabsf(z) < 6.0f && along > 0.5f) { best_d = d; best = now - (s.t + u * (e.t - s.t)); }
            else if (best >= 0.0 && d > best_d + 100.0f) break;    // past the nearest place of the newest pass
        }
        return best;
    }

private:
    enum { kKeep = 1200 };
    static constexpr float kNear = 18.0f;    // metres across the road
    struct Spot { double t; float p[3]; };
    struct Trail { std::vector<Spot> at; long long n = 0; };
    static bool heading(const Trail& r, float* way)
    {
        if (r.n < 2) return false;
        const Spot &e = r.at[(r.n - 1) % kKeep], &s = r.at[(r.n - 2) % kKeep];
        const float dx = e.p[0] - s.p[0], dy = e.p[1] - s.p[1], l = sqrtf(dx * dx + dy * dy);
        if (l < 0.1f) return false;
        way[0] = dx / l; way[1] = dy / l;
        return true;
    }
    Trail trail_[MAX_CARS];
};

// ---- what to say ------------------------------------------------------------------------------------------------------------------------

class Engineer {
public:
    void reset()
    {
        trails_.clear();
        for (Wait& w : wait_) w.on = false;
        lap_ = -1;
        report_at_ = 0.0;
        place_said_ = place_seen_ = 0;
        fuel_start_ = -1.0f; per_lap_ = 0.0f; fuel_was_ = -1.0f; refuelled_ = false; short_ = false;
        tyre_half_[0] = tyre_half_[1] = tyre_gone_[0] = tyre_gone_[1] = false;
        gap_[0] = gap_[1] = Gap();
        brake_at_ = -10.0; place_at_ = -100.0; gap_at_ = -1.0; back_ = 0;
        brakes_.clear(); brakes_ref_.clear(); whole_ = false;
        end_said_ = false;
        best_was_ = 0;
        lap_ms_ = 0;
        trail_at_ = -1.0;
    }

    // One look. quiet: something speaks now, or the spotter is about to. true: say `out` now.
    bool step(const Look& k, int level, bool quiet, Line* out)
    {
        // Started again, or another race: the laps or the lap's clock went back, for a quarter of a second (the two change one after the other).
        const bool back = lap_ >= 0 && !k.finished && (end_said_ || k.lap < lap_ || (k.lap == lap_ && k.lap_ms + 1000 < lap_ms_));
        if (back) { if (++back_ < 5) return false; reset(); }
        back_ = 0;
        lap_ms_ = k.lap_ms;
        if (k.brake > 0.1f) brake_at_ = k.t;
        road(k);
        if (trail_at_ < 0.0 || k.t - trail_at_ >= 0.045) { trails_.add(k.t, k); trail_at_ = k.t; }
        if (k.finished) {
            if (!end_said_) {
                end_said_ = true;
                for (Wait& w : wait_) w.on = false;
                if (k.position > 0 && lap_ > 0) want(k.t, S_END, k.position, 0, 20.0);
            }
        } else {
            laps(k);
            places(k);
            tyres(k);
            gaps(k);
            if (k.fuel_cap > 0.0f) {
                if (fuel_was_ >= 0.0f && k.fuel > fuel_was_ + 0.002f * k.fuel_cap) { refuelled_ = true; wait_[S_BOX].on = wait_[S_FUEL].on = false; }
                fuel_was_ = k.fuel;
            }
        }
        if (quiet) return false;
        for (int i = 0; i < S_COUNT; i++) {
            Wait& w = wait_[i];
            if (!w.on) continue;
            if (k.t > w.until || need(i) > level) { w.on = false; continue; }
            if (!calm(k, k.t - w.since)) return false;          // the braking zone: everything waits
            w.on = false;
            *out = w.line;
            if (i == S_POSITION) { place_said_ = w.line.n; place_at_ = k.t; }
            if (i == S_GAP_AHEAD || i == S_GAP_BEHIND) {        // the gap as it is now, not as it was when it was thought of
                Gap& g = gap_[i - S_GAP_AHEAD];
                if (g.now < 0.0f) continue;
                out->ms = (uint32_t)(g.now * 1000.0f + 0.5f);
                const float by = g.now - g.said;               // since it was said last, or since that car is there
                out->n = g.said < 0.0f || k.t - g.said_at < 15.0 ? 0 : by <= -0.25f ? 1 : by >= 0.25f ? 2 : 0;
                g.said = g.now; g.said_at = k.t;
            }
            return true;
        }
        return false;
    }

    // The sentence was cut off by the spotter: the important ones once more.
    void cut(const Line& l, double t) { if (l.say >= 0 && l.say <= S_FUEL && !wait_[l.say].on) want(t, l.say, l.n, l.ms, 15.0); }

    float per_lap() const { return per_lap_; }
    float gap_now(int which) const { return gap_[which & 1].now; }

private:
    struct Wait { bool on = false; double since = 0.0, until = 0.0; Line line; };
    struct Gap { int car = -1; float now = -1.0f, said = -1.0f; double said_at = -100.0, since = 0.0; };
    static int need(int say) { return say <= S_FUEL || say == S_POSITION || say == S_TOGO ? IMPORTANT : TALKATIVE; }

    void want(double t, int say, int n, uint32_t ms, double keep)
    {
        Wait& w = wait_[say];
        if (!w.on) w.since = t;
        w.on = true;
        w.until = t + keep;
        w.line.say = say; w.line.n = n; w.line.ms = ms;
    }

    // ---- where the last lap braked ----
    void road(const Look& k)
    {
        if (k.lap_m < 0.0f || k.lap_m > 60000.0f) return;
        const size_t i = (size_t)(k.lap_m / 10.0f);
        if (brakes_.size() <= i) brakes_.resize(i + 1, 0);
        if (k.brake > 0.1f) brakes_[i] = 1;
    }
    bool calm(const Look& k, double waited) const
    {
        if (k.t - brake_at_ < 0.8) return waited > 45.0;        // someone who always brakes hears it too
        if (waited > 10.0 || k.lap_m < 0.0f || brakes_ref_.size() < 20) return true;
        const float far_ = k.speed * 3.0f;
        const size_t from = (size_t)(k.lap_m / 10.0f), n = brakes_ref_.size();
        for (size_t i = 0; i <= (size_t)(far_ / 10.0f); i++)
            if (brakes_ref_[(from + i) % n]) return false;
        return true;
    }

    // ---- over the line ----
    void laps(const Look& k)
    {
        if (lap_ < 0) {
            lap_ = k.lap;
            best_was_ = k.best_ms;
            fuel_start_ = k.lap >= 1 && k.lap_ms < 1500 ? k.fuel : -1.0f;
            whole_ = k.lap_ms < 1500;
            return;
        }
        if (k.lap > lap_) {
            const bool next = k.lap == lap_ + 1;
            if (k.fuel_cap > 0.0f && next && fuel_start_ >= 0.0f && !refuelled_ && lap_ >= 1) {
                const float used = fuel_start_ - k.fuel;
                if (used > 0.001f * k.fuel_cap) per_lap_ = per_lap_ > 0.0f ? 0.5f * (per_lap_ + used) : used;
            }
            fuel_start_ = k.fuel;
            refuelled_ = false;
            if (whole_ && next && lap_ >= 1 && brakes_.size() >= 20) brakes_ref_ = brakes_;
            brakes_.clear();
            whole_ = next;
            report_at_ = lap_ >= 1 ? k.t + 0.5 : 0.0;           // the game has the lap's time by then
            lap_ = k.lap;
            if (k.laps_total > 1 && k.lap == k.laps_total) want(k.t, S_FINAL, 0, 0, 40.0);
            const int togo = k.laps_total - k.lap + 1;          // this lap is one of them
            if (k.laps_total >= 2 * togo && (togo == 2 || togo == 3 || togo == 5 || togo == 10)) want(k.t, S_TOGO, togo, 0, 40.0);
            if (lap_ >= 2) fuel(k);
        }
        if (report_at_ > 0.0 && k.t >= report_at_) {
            report_at_ = 0.0;
            if (k.last_ms > 5000 && k.last_ms < 3600000u) {
                const bool better = best_was_ > 0 && k.last_ms < best_was_;
                wait_[S_LAP].on = wait_[S_BEST].on = false;
                want(k.t, better ? S_BEST : S_LAP, 0, k.last_ms, 25.0);
            }
            if (k.best_ms) best_was_ = k.best_ms;
            for (int i = 0; i < 2; i++) if (gap_[i].now >= 0.0f) want(k.t, S_GAP_AHEAD + i, 0, 0, 30.0);
        }
    }

    void fuel(const Look& k)
    {
        if (k.fuel_cap <= 0.0f || per_lap_ <= 0.0f) return;
        const float last = k.fuel / per_lap_;                  // laps the tank holds from the line on
        const int todo = k.laps_total > 0 ? k.laps_total - k.lap + 1 : 1 << 20;   // this one included
        if (last >= (float)todo + 0.05f) {
            if (short_) want(k.t, S_FUEL_END, 0, 0, 40.0);
            short_ = false;
            return;
        }
        short_ = true;
        const int n = (int)(last - 0.05f);                     // a little in hand
        if (n <= 1) { if (todo > 1) want(k.t, S_BOX, 0, 0, 60.0); }
        else if (n <= 3 || n == 5) want(k.t, S_FUEL, n, 0, 40.0);
    }

    void places(const Look& k)
    {
        if (k.position <= 0) return;
        if (!place_said_ || (k.lap <= 1 && k.lap_ms < 15000)) { place_said_ = place_seen_ = k.position; place_since_ = k.t; return; }   // the start
        if (k.position != place_seen_) { place_seen_ = k.position; place_since_ = k.t; }
        if (place_seen_ == place_said_) { wait_[S_POSITION].on = false; return; }
        if (k.t - place_since_ >= 3.0 && k.t - place_at_ >= 10.0 && !wait_[S_POSITION].on) want(k.t, S_POSITION, place_seen_, 0, 20.0);
        else if (wait_[S_POSITION].on && wait_[S_POSITION].line.n != place_seen_) wait_[S_POSITION].on = false;   // changed again meanwhile
    }

    void tyres(const Look& k)
    {
        if (!k.wear_ok) return;
        int half = 0, gone = 0;
        for (int a = 0; a < 2; a++) {
            const float w = fmaxf(k.wear[2 * a], k.wear[2 * a + 1]);
            if (w < 0.2f) tyre_half_[a] = tyre_gone_[a] = false;    // new ones
            if (w >= 0.5f && !tyre_half_[a]) { tyre_half_[a] = true; half |= 1 << a; }
            if (w >= 0.85f && !tyre_gone_[a]) { tyre_gone_[a] = true; gone |= 1 << a; }
        }
        // The other axle a moment behind: one sentence for both.
        for (int a = 0; a < 2; a++) {
            const float w = fmaxf(k.wear[2 * a], k.wear[2 * a + 1]);
            if (half && !(half & 1 << a) && !tyre_half_[a] && w >= 0.45f) { tyre_half_[a] = true; half |= 1 << a; }
            if (gone && !(gone & 1 << a) && !tyre_gone_[a] && w >= 0.8f) { tyre_gone_[a] = true; gone |= 1 << a; }
        }
        if (gone) want(k.t, S_TYRES, 3 + (gone == 3 ? 2 : gone - 1), 0, 60.0);
        else if (half) want(k.t, S_TYRES, half == 3 ? 2 : half - 1, 0, 60.0);
    }

    void gaps(const Look& k)
    {
        if (k.t - gap_at_ < 0.5 && k.t >= gap_at_ && gap_[0].car == k.ahead && gap_[1].car == k.behind) return;
        gap_at_ = k.t;
        for (int i = 0; i < 2; i++) {
            Gap& g = gap_[i];
            const int c = i ? k.behind : k.ahead;
            if (c != g.car) { g = Gap(); g.car = c; g.since = k.t; wait_[S_GAP_AHEAD + i].on = false; }
            g.now = -1.0f;
            if (c < 0 || c >= k.cars || k.me < 0 || k.me >= k.cars) continue;
            const int led = i ? k.me : c, chaser = i ? c : k.me;
            const double s = trails_.gap(k.t, k, led, chaser);
            const int laps = k.car[led].lap - k.car[chaser].lap;   // one more: it is over the line already, or a lap ahead
            if (s < 0.0 || s > 60.0 || laps < 0 || laps > 1 || (laps == 1 && (k.car[led].lap_ms > (uint32_t)(s * 1000.0) + 700 || k.car[chaser].lap_ms < 3000))) continue;
            g.now = (float)s;
            if (g.said < 0.0f) { if (k.t - g.since > 5.0) { g.said = g.now; g.said_at = k.t; } continue; }
            if (fabsf(g.now - g.said) >= 1.0f && k.t - g.said_at >= 20.0 && g.now < 15.0f && k.lap >= 1) want(k.t, S_GAP_AHEAD + i, 0, 0, 10.0);
        }
    }

    Trails trails_;
    Wait wait_[S_COUNT];
    int lap_ = -1;
    uint32_t lap_ms_ = 0, best_was_ = 0;
    double report_at_ = 0.0, trail_at_ = -1.0, gap_at_ = 0.0, brake_at_ = -10.0, place_since_ = 0.0, place_at_ = -100.0;
    int place_said_ = 0, place_seen_ = 0, back_ = 0;
    float fuel_start_ = -1.0f, per_lap_ = 0.0f, fuel_was_ = -1.0f;
    bool refuelled_ = false, short_ = false, whole_ = false, end_said_ = false;
    bool tyre_half_[2] = {false, false}, tyre_gone_[2] = {false, false};
    Gap gap_[2];
    std::vector<uint8_t> brakes_, brakes_ref_;
};

}  // namespace gt5eng
