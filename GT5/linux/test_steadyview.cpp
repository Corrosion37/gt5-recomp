// The cockpit's steady view (src/gt5_steadyview.h) on made-up roads, without the game: g++ -O1 test_steadyview.cpp && ./a.out
#include "../src/gt5_steadyview.h"
#include <stdio.h>
#include <stdlib.h>

static int bad, checks;
#define CHECK(x) do { checks++; if (!(x)) { bad++; printf("WRONG line %d: %s\n", __LINE__, #x); } } while (0)

static void view(float r[4][3], float head, float pitch, float roll, float x, float y, float z)
{
    const float hx = sinf(head), hz = -cosf(head), cp = cosf(pitch), sp = sinf(pitch);
    const float b[3] = {-cp * hx, -sp, -cp * hz}, r0[3] = {-hz, 0, hx};
    const float u[3] = {b[1] * r0[2] - b[2] * r0[1], b[2] * r0[0] - b[0] * r0[2], b[0] * r0[1] - b[1] * r0[0]};
    for (int i = 0; i < 3; i++) { r[0][i] = r0[i] * cosf(roll) + u[i] * sinf(roll); r[1][i] = u[i] * cosf(roll) - r0[i] * sinf(roll); r[2][i] = b[i]; }
    r[3][0] = x; r[3][1] = y; r[3][2] = z;
}
static float pitch_of(float r[4][3]) { return asinf(-r[2][1]); }
static float head_of(float r[4][3]) { return atan2f(-r[2][0], r[2][2]); }
static float roll_of(float r[4][3])
{
    const float f = sqrtf(r[2][0] * r[2][0] + r[2][2] * r[2][2]);
    return asinf(r[0][1] / f);
}
static float square(float r[4][3])              // how far from three unit vectors at right angles
{
    float w = 0;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) {
        const float d = r[i][0] * r[j][0] + r[i][1] * r[j][1] + r[i][2] * r[j][2] - (i == j);
        if (fabsf(d) > w) w = fabsf(d);
    }
    const float h = (r[0][1] * r[1][2] - r[0][2] * r[1][1]) * r[2][0] + (r[0][2] * r[1][0] - r[0][0] * r[1][2]) * r[2][1] + (r[0][0] * r[1][1] - r[0][1] * r[1][0]) * r[2][2];
    return fabsf(h - 1) > w ? fabsf(h - 1) : w;
}

int main()
{
    const float pi = 3.14159265f;
    float r[4][3], g[4][3];
    // Off: nothing is touched. The first picture: as the game has it, in every direction.
    { SteadyView s; view(r, 1, .1f, .1f, 1, 2, 3); memcpy(g, r, sizeof g); CHECK(!steady_step(s, r, .01f, steady_amount(0))); CHECK(!memcmp(g, r, sizeof g)); }
    for (int i = 0; i < 24; i++) {
        SteadyView s; const float h = i * pi / 12 - pi;
        view(r, h, .2f, -.3f, 100, 5, -40); memcpy(g, r, sizeof g);
        CHECK(steady_step(s, r, .01f, steady_amount(2)));
        float w = 0; for (int a = 0; a < 12; a++) w = fmaxf(w, fabsf(r[0][a] - g[0][a]));
        CHECK(w < 1e-5f);
    }
    for (int level = 1; level <= 3; level++) for (int fps = 30; fps <= 240; fps *= 2) {
        const SteadyAmount a = steady_amount(level);
        const float dt = 1.0f / fps, v = 50.0f;
        // Shaking over kerbs, 8 times a second, 1 degree and 1 cm: most of it is gone, the direction is untouched.
        { SteadyView s; float in = 0, out = 0, iy = 0, oy = 0, hd = 0, sq = 0;
          for (int n = 0; n < 4 * fps; n++) {
              const float t = n * dt, p = .01745f * sinf(2 * pi * 8 * t), y = .01f * sinf(2 * pi * 8 * t + 1), h = .4f * sinf(t);
              view(r, h, p, p * .5f, 0, y, -v * t); steady_step(s, r, dt, a);
              if (t < 2) continue;
              in += p * p; out += pitch_of(r) * pitch_of(r); iy += y * y; oy += r[3][1] * r[3][1];
              hd = fmaxf(hd, fabsf(head_of(r) - h)); sq = fmaxf(sq, square(r));
          }
          const float turn = sqrtf(out / in), height = sqrtf(oy / iy);
          if (fps == 120) printf("level %d: shaking at 8 a second: %.0f %% of the turn left, %.0f %% of the height\n", level, turn * 100, height * 100);
          CHECK(turn < (level == 1 ? .55f : level == 2 ? .30f : .20f)); CHECK(height < (level == 1 ? .75f : .55f)); CHECK(hd < 1e-3f); CHECK(sq < 1e-4f); }
        // Up a hill of 10 % for eight seconds: after 12 T the view is the car's again, and the eye is at its place in the seat, also with
        // pictures that come unevenly.
        { SteadyView s; float x = 0, worst = 0, jump = 0, last = 0; srand(1);
          for (int n = 0; n < 8 * fps; n++) {
              const float d = dt * (.5f + (rand() % 100) / 100.0f), y = .1f * x, t = n * dt;
              view(r, 0, .0997f, 0, 0, y, -x); steady_step(s, r, d, a);
              const float off = r[3][1] - y;
              if (t > 12 * a.seconds) { worst = fmaxf(worst, fabsf(off)); jump = fmaxf(jump, fabsf(off - last)); }
              last = off; x += v * dt * (.5f + (rand() % 100) / 100.0f);
          }
          CHECK(fabsf(pitch_of(r) - .0997f) < .001f); CHECK(worst < .001f); CHECK(jump < .0005f); }
        // A hard hit (20 degrees at once, 30 cm up): never more than the limit away, and back within a few T.
        { SteadyView s; float most = 0, up = 0;
          for (int n = 0; n < 4 * fps; n++) {
              const float t = n * dt, p = t < 1 ? 0 : .35f, y = t < 1 ? 0 : .3f;
              view(r, 2, p, -p, 0, y, 0); steady_step(s, r, dt, a);
              most = fmaxf(most, fabsf(pitch_of(r) - p)); most = fmaxf(most, fabsf(roll_of(r) + p)); up = fmaxf(up, fabsf(r[3][1] - y));
          }
          CHECK(most <= a.turn + 1e-4f); CHECK(most > a.turn * .8f); CHECK(up <= a.height + 1e-4f); CHECK(fabsf(pitch_of(r) - .35f) < a.turn * .02f + 1e-4f); }
    }
    // Two pictures at the same time, a pause, another place, the roof: no jump, no wrong numbers.
    { SteadyView s; const SteadyAmount a = steady_amount(3);
      for (int n = 0; n < 50; n++) { view(r, 0, n & 1 ? .02f : 0, 0, 0, 0, -n * .3f); steady_step(s, r, .006f, a); }
      const float was = pitch_of(r); view(r, 0, .02f, 0, 0, 0, -49 * .3f); steady_step(s, r, 0, a); CHECK(fabsf(pitch_of(r) - was) < 1e-4f);
      view(r, 0, .1f, 0, 0, 0, -15); steady_step(s, r, 2.0f, a); CHECK(fabsf(pitch_of(r) - .1f) < 1e-5f);
      view(r, 0, 0, 0, 500, 0, 0); steady_step(s, r, .006f, a); CHECK(fabsf(pitch_of(r)) < 1e-5f && r[3][1] == 0);
      view(r, 0, 0, 3, 500, 0, 0); memcpy(g, r, sizeof g); CHECK(!steady_step(s, r, .006f, a)); CHECK(!memcmp(g, r, sizeof g));
      view(r, 0, 1.4f, 0, 500, 0, 0); memcpy(g, r, sizeof g); CHECK(!steady_step(s, r, .006f, a)); CHECK(!memcmp(g, r, sizeof g));
      view(r, 0, NAN, 0, 500, 0, 0); CHECK(!steady_step(s, r, .006f, a)); }
    printf("%d checks, %d wrong\n", checks, bad);
    return bad != 0;
}
