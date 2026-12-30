/* test_cut_picture.c - rsx_cut_picture.h: which picture of a replay is left out at a change of camera. The numbers are those of a
 * replay on Europe 1.00 (draws into the 3D picture's surface before and after its depth is copied). Exit 0 = all right.
 * Build: cc -I<ps3recomp>/libs/video test_cut_picture.c */
#include "rsx_cut_picture.h"
static int s_bad;
static unsigned long long s_ms = 1000;
static void ok(int good, const char* what) { printf("  %s %s\n", good ? "ok   " : "WRONG", what); s_bad += !good; }
static int picture(rsx_cut_picture* c, int replay, unsigned first, unsigned late)
{
    s_ms += 17;
    rsx_cut_picture_draw(c, 0, 316);                 /* shadow maps */
    if (first) rsx_cut_picture_draw(c, 1, first);
    rsx_cut_picture_draw(c, 0, 1);                   /* the depth's copy */
    if (late) rsx_cut_picture_draw(c, 1, late);
    rsx_cut_picture_draw(c, 0, 12);                  /* what follows, into the display buffer */
    rsx_cut_picture_end(c, replay, s_ms, 1);
    const int hit = c->now;
    rsx_cut_picture_end(c, replay, s_ms + 1, 1);     /* the second flip, with nothing drawn */
    const int still = c->now;
    c->now = 0;                                      /* the renderer has shown it */
    return hit && still ? 1 : hit || still ? -1 : 0;
}
int main(void)
{
    static const unsigned real[][2] = {{276, 174}, {201, 323}, {111, 169}, {61, 150}, {61, 157}, {122, 176}, {197, 164}, {319, 177}, {74, 165}, {346, 188}, {119, 157}};
    static const unsigned black[][2] = {{64, 1}, {69, 1}, {65, 1}, {55, 1}};
    rsx_cut_picture c = {0};
    int bad = 0;
    for (int k = 0; k < 40; k++) bad += picture(&c, 1, real[k % 11][0], real[k % 11][1]) != 0;
    ok(!bad, "a replay's ordinary pictures: all shown");
    for (int i = 0; i < 4; i++) {
        bad += picture(&c, 1, black[i][0], black[i][1]) != 1 || !c.fresh;
        bad += picture(&c, 1, real[i][0], real[i][1]) != 0 || c.fresh;
        for (int k = 0; k < 60; k++) bad += picture(&c, 1, 100, 160) != 0;
    }
    ok(!bad && c.n == 4, "the four black ones: left out, and the next one starts without history");
    bad = picture(&c, 1, 64, 1) != 1;
    for (int k = 0; k < 10; k++) bad += picture(&c, 1, 64, 1) != 0;
    ok(!bad, "pictures that stay that way: only the first");
    picture(&c, 1, 100, 160); picture(&c, 1, 64, 1);
    ok(c.n == 5, "another within a quarter of a second: shown");
    for (int k = 0; k < 60; k++) picture(&c, 0, 100, 160);
    ok(picture(&c, 0, 64, 1) == 0, "a race, not a replay: shown");
    for (int k = 0; k < 60; k++) picture(&c, 1, 100, 160);
    ok(picture(&c, 1, 0, 0) == 0, "a menu, no 3D picture at all: shown");
    for (int k = 0; k < 60; k++) picture(&c, -1, 100, 160);
    ok(picture(&c, -1, 64, 1) == 0, "a game that can't say whether it is a replay: shown");
    rsx_cut_picture d = {0}; d.off = 2;
    picture(&d, 1, 100, 160);
    ok(picture(&d, 1, 64, 1) == 0, "switched off: shown");
    /* the line about a 3D picture that is black for a moment */
    rsx_cut_picture e = {0}; rsx_dark_picture k = {0};
    unsigned f = 100;
    for (int i = 0; i < 300; i++, f++) { e.any = 1; e.first = 200; e.late = 160; rsx_cut_picture_end(&e, 0, f, f); rsx_dark_picture_sample(&k, &e, 80.0f + (float)(i % 9), f, 0); }
    ok(!k.n, "a race as ever: nothing said");
    for (int i = 0; i < 3; i++, f++) { e.any = 1; e.first = 60; e.late = 1; rsx_cut_picture_end(&e, 0, f, f); rsx_dark_picture_sample(&k, &e, 0.4f, f, 0); }
    ok(!k.n && k.dark == 3, "black for three pictures: waits for the end");
    rsx_dark_picture_sample(&k, &e, 78.0f, f++, 0);
    ok(k.n == 1 && !k.dark, "back again: one line");
    for (int i = 0; i < 60; i++) rsx_dark_picture_sample(&k, &e, 1.0f, f++, 0);
    for (int i = 0; i < 60; i++) rsx_dark_picture_sample(&k, &e, 90.0f, f++, 0);
    ok(k.n == 1, "black for a second, a fade: nothing said");
    for (int i = 0; i < 400; i++) rsx_dark_picture_sample(&k, &e, 90.0f - 0.22f * (float)i, f++, 0);
    ok(k.n == 1, "darker and darker, a tunnel: nothing said");
    for (int i = 0; i < 100; i++) rsx_dark_picture_sample(&k, &e, 5.0f, f++, 0);
    rsx_dark_picture_sample(&k, &e, 0.0f, f++, 0); rsx_dark_picture_sample(&k, &e, 5.0f, f++, 0);
    ok(k.n == 1, "a track by night, dark anyway: nothing said");
    for (int i = 0; i < 100; i++) rsx_dark_picture_sample(&k, &e, 80.0f, f++, 1);
    rsx_dark_picture_sample(&k, &e, 0.0f, f++, 1); rsx_dark_picture_sample(&k, &e, 80.0f, f++, 1);
    ok(k.n == 1, "a replay: nothing said");
    printf(s_bad ? "FAILED: %d\n" : "all right\n", s_bad);
    return s_bad != 0;
}
