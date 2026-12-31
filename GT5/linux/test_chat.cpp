// The votes of a stream's chat (src/gt5_chat_votes.h) without the game and without a network: g++ -std=c++20 test_chat.cpp && ./a.out
#include "../src/gt5_chat_votes.h"

#include <math.h>
#include <stdio.h>

#include <map>

using namespace chat;

static int s_bad;
static void check(bool ok, const char* what)
{
    printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) s_bad++;
}

int main()
{
    // the channel, as people write it
    check(channel_name("SomeBody_12") == "somebody_12" && channel_name(" #somebody ") == "somebody" && channel_name("@somebody") == "somebody",
          "a channel's name, with a # or an @");
    check(channel_name("https://www.twitch.tv/Somebody?x=1") == "somebody" && channel_name("twitch.tv/somebody/about") == "somebody",
          "... or the address of its page");
    check(channel_name("").empty() && channel_name("two words,x").empty() && channel_name("a\r\nJOIN #b").empty() && channel_name("\xD0\xB8\xD0\xBC\xD1\x8F").empty() &&
              channel_name("abcdefghijklmnopqrstuvwxyz").empty(),
          "no name: nothing, signs that aren't in one, too long");

    // the server's lines
    Line l = parse("PING :tmi.twitch.tv", "me");
    check(l.kind == Line::PING && l.text == ":tmi.twitch.tv", "a ping, and what goes back");
    check(parse(":tmi.twitch.tv 366 justinfan1 #me :End of /NAMES list", "me").kind == Line::JOINED, "in the channel");
    check(parse(":tmi.twitch.tv RECONNECT", "me").kind == Line::AGAIN, "asked to connect again");
    l = parse(":ann!ann@ann.tmi.twitch.tv PRIVMSG #Me :power now", "me");
    check(l.kind == Line::SAID && l.who == "ann" && l.text == "power now", "somebody says something");
    l = parse("@badges=;color=#FF0000 :ann!ann@ann.tmi.twitch.tv PRIVMSG #me :hud", "me");
    check(l.kind == Line::SAID && l.who == "ann" && l.text == "hud", "... with tags before it");
    l = parse(":ann!ann@ann.tmi.twitch.tv PRIVMSG #me :\x01" "ACTION heavy\x01", "me");
    check(l.kind == Line::SAID && l.text == "heavy", "... with /me");
    check(parse(":ann!ann@x PRIVMSG #other :power", "me").kind == Line::NONE && parse(":ann!ann@x PRIVMSG me :power", "me").kind == Line::NONE,
          "another channel, a private line: nothing");
    bool quiet = true;
    for (const char* s : {"", " ", ":", ":a", "@", "@x", ":a PRIVMSG", ":a PRIVMSG #me", "PRIVMSG #me :power", "PING", ":x!y PRIVMSG # :", "\x01\x01"})
        if (parse(s, "me").kind == Line::SAID && parse(s, "me").text == "power") quiet = false;
    check(quiet, "broken lines: nothing");

    // what is a vote
    const int c[3] = {POWER, HUD, MIRROR};
    check(vote_of("power", c) == 0 && vote_of("HUD", c) == 1 && vote_of("!mirror", c) == 2 && vote_of("2", c) == 1 && vote_of("#3", c) == 2, "a word, a number");
    check(vote_of("POWER power!!", c) == 0 && vote_of("1 power", c) == 0 && vote_of("hud hud hud", c) == 1, "more than once");
    check(vote_of("power \xF3\xA0\x80\x80", c) == 0, "with the invisible sign some chats put behind a line said twice");
    check(vote_of("more power would help", c) < 0 && vote_of("3 laps to go", c) < 0 && vote_of("power hud", c) < 0 && vote_of("heavy", c) < 0 &&
              vote_of("", c) < 0 && vote_of("4", c) < 0 && vote_of("11", c) < 0 && vote_of("\xF3\xA0\x80\x80", c) < 0,
          "talk isn't one, nor two at once, nor what isn't up");
    const int two[3] = {POWER, HUD, -1};
    check(vote_of("3", two) < 0 && vote_of("2", two) == 1, "with two choices there is no third");

    // a round
    const unsigned all = kOnCar | kOnView;
    Rounds r(1);
    check(r.show().phase == Rounds::WAITING && !r.drive(1.0, all) && r.show().phase == Rounds::WAITING, "a race begins: nothing yet");
    for (int i = 0; i < 4; i++) r.drive(1.0, all);
    Rounds::Show s = r.show();
    check(s.phase == Rounds::VOTING && s.left > 89.0 && s.left <= 90.0 && s.choice[0] != s.choice[1] && s.choice[1] != s.choice[2] && s.choice[0] != s.choice[2],
          "after five seconds: three different things for 90 seconds");
    r.vote("ann", 1); r.vote("ANN", 1); r.vote("bob", 1); r.vote("cid", 0);
    check(r.show().votes[0] == 1 && r.show().votes[1] == 2 && r.show().votes[2] == 0, "one vote each, however the name is written");
    r.vote("ann", 2);
    check(r.show().votes[1] == 1 && r.show().votes[2] == 1, "a changed mind");
    r.vote("dan", 2); r.vote("eve", 3); r.vote("eve", -1);
    double t = 0.0;
    bool said = false;
    while (!said && t < 200.0) { said = r.drive(0.5, all); t += 0.5; }
    check(said && fabs(t - 90.0) <= 0.5 && r.show().phase == Rounds::RUNNING && r.show().effect == s.choice[2], "after them: what has the most votes");
    r.vote("fay", 0);
    const int won = r.show().effect;
    t = 0.0; said = false;
    while (!said && t < 200.0) { said = r.drive(0.5, all); t += 0.5; }
    check(said && fabs(t - 30.0) <= 0.5 && r.show().phase == Rounds::VOTING && r.show().effect == -1 && r.show().votes[0] + r.show().votes[1] + r.show().votes[2] == 0,
          "for 30 seconds, then the next votes, from nothing");
    check(r.show().choice[0] != won && r.show().choice[1] != won && r.show().choice[2] != won, "what has just been isn't among them");
    t = 0.0; said = false;
    while (r.show().phase == Rounds::VOTING) { said = said || r.drive(0.5, all); t += 0.5; }
    check(!said && r.show().effect == -1, "nobody votes: nothing happens");
    while (r.show().phase == Rounds::RUNNING) { said = said || r.drive(0.5, all); t += 0.5; }
    check(!said && fabs(t - 120.0) <= 0.5, "a round is two minutes, whatever comes of it");
    bool back = false;
    for (int k = 0; k < 60 && !back; k++) {
        while (r.show().phase != Rounds::VOTING) r.drive(0.5, all);
        for (int i : r.show().choice) back = back || i == won;
        while (r.show().phase == Rounds::VOTING) r.drive(0.5, all);
    }
    check(back, "after a round without votes what has been may come again");

    // what can't be had
    r.reset();
    while (r.show().phase != Rounds::VOTING) r.drive(1.0, kOnView);
    bool view = true;
    for (int i : r.show().choice) view = view && (kOnView >> i & 1u);
    check(view, "a time trial: nothing that changes the car");
    r.vote("ann", 0); r.vote("bob", 0); r.vote("cid", 1);
    const int first = r.show().choice[0], next = r.show().choice[1];
    while (r.show().phase != Rounds::RUNNING) r.drive(1.0, kOnView & ~(1u << first));
    check(r.show().effect == next, "what can't be had any more doesn't win");
    check(r.drive(0.1, kOnView & ~(1u << next)) && r.show().effect == -1, "... and ends if it was on");
    r.reset();
    for (int i = 0; i < 300; i++) r.drive(1.0, 1u << HUD);
    check(r.show().phase == Rounds::WAITING, "one thing alone is no choice");
    for (int i = 0; i < 300 && r.show().phase != Rounds::VOTING; i++) r.drive(1.0, 1u << HUD | 1u << CAMERA);
    check(r.show().choice[2] == -1 && r.show().choice[0] >= 0 && r.show().choice[1] >= 0, "of two there are two");

    // fair, and enough room
    std::map<int, int> seen, tie;
    for (int k = 0; k < 3000; k++) {
        Rounds x((uint64_t)k * 7919 + 3);
        while (x.show().phase != Rounds::VOTING) x.drive(1.0, all);
        for (int i : x.show().choice) seen[i]++;
        x.vote("a", 0); x.vote("b", 2);
        const Rounds::Show w = x.show();
        while (x.show().phase != Rounds::RUNNING) x.drive(1.0, all);
        tie[x.show().effect == w.choice[0] ? 0 : x.show().effect == w.choice[2] ? 2 : 1]++;
    }
    bool even = seen.size() == EFFECTS;
    for (const auto& [e, n] : seen) even = even && n > 1300 && n < 1700;
    check(even, "each of the six comes up as often");
    check(tie[1] == 0 && tie[0] > 1300 && tie[2] > 1300, "as many votes: by chance");
    r.reset();
    while (r.show().phase != Rounds::VOTING) r.drive(1.0, all);
    char name[24];
    for (int i = 0; i < 25000; i++) { snprintf(name, sizeof name, "viewer%d", i); r.vote(name, i % 3); }
    check(r.show().votes[0] + r.show().votes[1] + r.show().votes[2] == (int)kMostVoters, "20,000 voters, no two taken for one; more aren't counted");
    r.drive(1e9, all); r.drive(-5.0, all); r.drive(nan(""), all);
    check(r.show().left > 0.0 && r.show().left <= 90.0, "a clock that jumps");

    printf("%d failed\n", s_bad);
    return s_bad != 0;
}
