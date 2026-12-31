// gt5_chat_votes.h - [chat] the votes of a stream's chat: which line is one, and the rounds. Nothing of the game and nothing of the
// network in here (linux/test_chat.cpp tries it). gt5_chat.cpp puts it to use.
//
// Two minutes a round: 90 seconds of voting between three things, then the one with the most votes for 30 seconds. The clock only runs
// while the player drives. A viewer has one vote a round and may change it. Who voted is kept as a number made from the name and
// a random one that is new with every round: nothing of a name stays.
#pragma once

#include <stdint.h>

#include <algorithm>
#include <random>
#include <string>
#include <string_view>
#include <vector>

namespace chat {

enum Effect { POWER, SLOW, HEAVY, CAMERA, HUD, MIRROR, EFFECTS };
// What a viewer types. In English for everybody: a chat is.
inline const char* word(int e)
{
    static const char* const k[EFFECTS] = {"power", "slow", "heavy", "camera", "hud", "mirror"};
    return e >= 0 && e < EFFECTS ? k[e] : "";
}
constexpr unsigned kOnCar = 1u << POWER | 1u << SLOW | 1u << HEAVY;       // changes how the car drives
constexpr unsigned kOnView = 1u << CAMERA | 1u << HUD | 1u << MIRROR;

constexpr int kChoices = 3;
constexpr double kFirst = 5.0, kVoting = 90.0, kRunning = 30.0;          // seconds
constexpr size_t kMostVoters = 20000;                                     // a round; more aren't counted

inline char low(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }

// The channel as the player wrote it (its name, with a # or an @, the address of its page) -> its name, "" = that is none.
inline std::string channel_name(std::string_view s)
{
    std::string t;
    for (char c : s) if ((unsigned char)c > ' ') t += low(c);
    const size_t site = t.find("twitch.tv/");
    if (site != std::string::npos) t.erase(0, site + 10);
    while (!t.empty() && (t[0] == '#' || t[0] == '@')) t.erase(0, 1);
    const size_t end = t.find_first_of("/?&");
    if (end != std::string::npos) t.resize(end);
    if (t.empty() || t.size() > 25) return "";
    for (char c : t) if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return "";
    return t;
}

struct Line {
    enum Kind { NONE, PING, JOINED, SAID, AGAIN } kind = NONE;            // AGAIN: the server asks for a new connection
    std::string_view who, text;                                           // PING: what goes back; SAID: who, and what
};

// One line of the server's, without its end.
inline Line parse(std::string_view s, std::string_view channel)
{
    Line l;
    const auto next = [&s] {
        const size_t e = s.find(' ');
        std::string_view w = s.substr(0, e);
        s.remove_prefix(e == std::string_view::npos ? s.size() : e + 1);
        while (!s.empty() && s[0] == ' ') s.remove_prefix(1);
        return w;
    };
    if (!s.empty() && s[0] == '@') next();                                // tags
    std::string_view from;
    if (!s.empty() && s[0] == ':') { from = next(); from.remove_prefix(1); }
    const std::string_view what = next();
    if (what == "PING") { l.kind = Line::PING; l.text = s; return l; }
    if (what == "RECONNECT") { l.kind = Line::AGAIN; return l; }
    if (what == "366") { l.kind = Line::JOINED; return l; }               // the end of the list of names: we are in
    if (what != "PRIVMSG") return l;
    std::string_view to = next();
    if (to.empty() || to[0] != '#') return l;
    to.remove_prefix(1);
    if (to.size() != channel.size() || !std::equal(to.begin(), to.end(), channel.begin(), [](char a, char b) { return low(a) == low(b); })) return l;
    if (!s.empty() && s[0] == ':') s.remove_prefix(1);
    constexpr std::string_view act = "\x01" "ACTION ";                    // "/me power"
    if (s.substr(0, act.size()) == act) { s.remove_prefix(act.size()); if (!s.empty() && s.back() == 1) s.remove_suffix(1); }
    l.who = from.substr(0, from.find('!'));
    if (l.who.empty()) return l;
    l.kind = Line::SAID;
    l.text = s;
    return l;
}

// What was said -> which of the choices it votes for, -1 = none. The word or the number and nothing else, as often as they like, with
// or without a "!" before it: "power" and "POWER power!!" are votes, "3 laps to go" and "more power would help" aren't.
inline int vote_of(std::string_view s, const int choice[kChoices])
{
    int v = -1;
    size_t at = 0;
    while (at < s.size()) {
        const auto letter = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (c & 0x80); };
        while (at < s.size() && !letter(s[at])) at++;
        size_t e = at;
        while (e < s.size() && letter(s[e])) e++;
        if (e == at) break;
        std::string w(s.substr(at, e - at));
        for (char& c : w) c = low(c);
        at = e;
        int k = -1;
        for (int i = 0; i < kChoices; i++)
            if (choice[i] >= 0 && (w == word(choice[i]) || (w.size() == 1 && w[0] == (char)('1' + i)))) k = i;
        // (Chats get the same line twice by an invisible character at its end: U+E0000 and the like, all bytes above 127.)
        if (k < 0 && v >= 0 && std::all_of(w.begin(), w.end(), [](char c) { return (c & 0x80) != 0; })) continue;
        if (k < 0 || (v >= 0 && k != v)) return -1;
        v = k;
    }
    return v;
}

class Rounds {
public:
    enum Phase { WAITING, VOTING, RUNNING };                              // WAITING: before the first
    struct Show {
        int phase = WAITING, choice[kChoices] = {0, 1, 2}, votes[kChoices] = {0, 0, 0};
        int effect = -1;                                                  // RUNNING: -1 = nobody voted
        double left = 0.0;                                                // seconds of this phase
    };

    explicit Rounds(uint64_t seed) : rnd_(seed) { reset(); }

    // A race begins: from the start again.
    void reset()
    {
        s_ = Show();
        s_.left = kFirst;
        voters_.clear();
    }

    // s: seconds driven since the last call. can: the effects that can be had now (bits). -> true when `effect` changed.
    bool drive(double s, unsigned can)
    {
        const int was = s_.phase == RUNNING ? s_.effect : -1;
        if (s_.phase == RUNNING && s_.effect >= 0 && !(can >> s_.effect & 1u)) s_.effect = -1;     // it can't be had any more
        s_.left -= s > 0.0 ? std::min(s, 1.0) : 0.0;
        if (s_.left <= 0.0) {
            if (s_.phase == VOTING) decide(can);
            else if (!begin(can)) { s_.phase = WAITING; s_.left = kFirst; }
        }
        return (s_.phase == RUNNING ? s_.effect : -1) != was;
    }

    // who voted for choice c (vote_of).
    void vote(std::string_view who, int c)
    {
        if (s_.phase != VOTING || c < 0 || c >= kChoices) return;
        const uint64_t id = number(who);
        const auto it = std::lower_bound(voters_.begin(), voters_.end(), id, [](const Voter& v, uint64_t i) { return v.id < i; });
        if (it != voters_.end() && it->id == id) {
            if (it->c == c) return;
            s_.votes[it->c]--;
            it->c = (uint8_t)c;
        } else {
            if (voters_.size() >= kMostVoters) return;
            voters_.insert(it, Voter{id, (uint8_t)c});
        }
        s_.votes[c]++;
    }

    const Show& show() const { return s_; }

private:
    struct Voter { uint64_t id; uint8_t c; };

    uint64_t number(std::string_view who) const
    {
        uint64_t h = salt_ ^ 0xcbf29ce484222325ull;
        for (char c : who) { h = (h ^ (uint8_t)low(c)) * 0x100000001b3ull; h ^= h >> 29; }
        h ^= salt_ >> 7 | salt_ << 57;
        h *= 0xbf58476d1ce4e5b9ull;
        return h ^ h >> 31;
    }

    bool begin(unsigned can)
    {
        int pick[EFFECTS], n = 0;
        for (int e = 0; e < EFFECTS; e++) if (can >> e & 1u) pick[n++] = e;
        std::shuffle(pick, pick + n, rnd_);
        // The one that has just been comes last: only when there aren't enough others.
        std::stable_partition(pick, pick + n, [this](int e) { return e != last_; });
        if (n < 2) return false;                                          // nothing to choose from
        s_.phase = VOTING;
        s_.left += kVoting;
        s_.effect = -1;
        for (int i = 0; i < kChoices; i++) { s_.choice[i] = i < n ? pick[i] : -1; s_.votes[i] = 0; }
        voters_.clear();
        salt_ = rnd_();
        return true;
    }

    void decide(unsigned can)
    {
        int best = 0, ties[kChoices], n = 0;
        for (int i = 0; i < kChoices; i++) {
            const int e = s_.choice[i], v = s_.votes[i];
            if (e < 0 || !(can >> e & 1u) || v <= 0 || v < best) continue;
            if (v > best) { best = v; n = 0; }
            ties[n++] = e;
        }
        s_.phase = RUNNING;
        s_.left += kRunning;
        s_.effect = n ? ties[rnd_() % (unsigned)n] : -1;                  // as many votes: by chance
        last_ = s_.effect;                                                // (a round without votes in between: it may come again)
        voters_.clear();
        salt_ = 0;
    }

    Show s_;
    std::vector<Voter> voters_;                                           // by id
    std::mt19937_64 rnd_;
    uint64_t salt_ = 0;
    int last_ = -1;
};

}  // namespace chat
