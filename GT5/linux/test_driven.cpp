// test_driven.cpp - does the player drive (src/gt5_driven.h)? Made-up races, an update of the driver every 60th of a second.
//   clang++ -std=c++17 -O2 -I../src test_driven.cpp -o test_driven
#include <stdio.h>

#include "gt5_driven.h"

namespace {

int s_bad, s_all;
void check(const char* what, bool ok) { s_all++; if (!ok) { s_bad++; printf("FAIL %s\n", what); } }

struct race {
    gt5_driven d;
    double t = 1000.0;
    int hands = 0, show = 0, n = 0;                // updates of the last stretch with each
    void run(double seconds, bool mine, bool display, uint32_t self = 0x1000)
    {
        hands = show = n = 0;
        for (const double end = t + seconds; t < end; t += 1.0 / 60.0, n++) {
            d.update(self, t, mine, display);
            hands += d.hands(t);
            show += d.show(t);
        }
    }
    void still(double seconds) { t += seconds; }   // no updates: paused, or loading
    bool none() const { return !hands && !show; }
    bool now(bool h, bool s) const { return d.hands(t) == h && d.show(t) == s; }
};

}  // namespace

int main()
{
    race r;
    check("nothing yet", r.now(false, false));
    r.run(20.0, true, false);  check("the page before a race: the car drives behind it, nobody holds it", r.none());
    r.still(3.0);
    r.run(0.1, true, true);    check("the race loads: free for a moment", r.none());
    r.run(15.0, false, true);  check("the cameras before the start", r.none());
    r.run(3.0, false, true);   check("the countdown", r.none());
    r.run(60.0, true, true);   check("driving", r.now(true, true) && r.n - r.hands <= 26 && r.n - r.show <= 26);
    r.run(20.0, false, true);  check("a pit stop: the displays stay, no pause", !r.d.hands(r.t) && r.show == r.n);
    r.run(30.0, true, true);   check("out again", r.now(true, true) && r.show == r.n);
    r.still(0.5);              check("a pause: not in the player's hands", !r.d.hands(r.t));
    r.still(30.0);
    r.run(2.0, true, true);    check("on again", r.now(true, true) && r.n - r.show <= 26);
    r.still(2.0);
    r.run(15.0, false, true);  check("begun anew from the pause: the cameras again", r.none());
    r.run(30.0, true, true);   check("and driving", r.now(true, true));
    r.run(0.2, false, true);   check("the finish: the AI has the car", !r.d.hands(r.t));
    r.run(10.0, false, false); check("the pages after a race", r.now(false, false) && r.show == 0);

    race two;                                      // two players: the other one is in the pits
    for (int i = 0; i < 600; i++, two.t += 1.0 / 60.0) { two.d.update(0x1000, two.t, true, true); two.d.update(0x2000, two.t, i < 60, true); }
    check("two players, one in the pits", two.now(true, true));
    race more;                                     // other drivers' addresses with every race
    for (uint32_t i = 0; i < 12; i++) { more.still(5.0); more.run(3.0, false, true, 0x1000 * (i + 1)); if (!more.none()) break; more.run(3.0, true, true, 0x1000 * (i + 1)); if (!more.now(true, true)) break; }
    check("twelve races", more.now(true, true) && more.t > 1090.0);

    printf("driven: %d of %d right\n", s_all - s_bad, s_all);
    return s_bad ? 1 : 0;
}
