// test_black_video.cpp - the phone dashboard's video (src/gt5_black_video.h): the file hangs together. With a name it is written out, to
// be looked at with ffprobe or a browser.
//   clang++ -std=c++17 -O2 -I../src test_black_video.cpp -o test_black_video && ./test_black_video [file.mp4]
#include <stdio.h>
#include <string.h>

#include "gt5_black_video.h"

namespace {

int s_bad, s_all;
void check(const char* what, bool ok) { s_all++; if (!ok) { s_bad++; printf("FAIL %s\n", what); } }

uint32_t rd(const std::string& s, size_t at) { uint32_t v = 0; for (int i = 0; i < 4; i++) v = v << 8 | (uint8_t)s[at + i]; return v; }

// The boxes from `at` to `end` fill it exactly; the tables that say where the pictures and the sound start go to `starts`.
bool boxes(const std::string& s, size_t at, size_t end, std::string* names, uint32_t starts[2], int* n)
{
    while (at + 8 <= end) {
        const uint32_t size = rd(s, at);
        const std::string name = s.substr(at + 4, 4);
        if (size < 8 || at + size > end) return false;
        *names += name + " ";
        if (name == "stco" && *n < 2) starts[(*n)++] = rd(s, at + 16);
        for (const char* in : {"moov", "trak", "mdia", "minf", "stbl", "dinf"})
            if (name == in && !boxes(s, at + 8, at + size, names, starts, n)) return false;
        at += size;
    }
    return at == end;
}

}  // namespace

int main(int argc, char** argv)
{
    const std::string m = blackvideo::mp4();
    std::string names;
    uint32_t starts[2] = {0, 0};
    int n = 0;
    check("every box ends where it says", boxes(m, 0, m.size(), &names, starts, &n));
    check("a picture track and a sound track", n == 2 && !names.compare(0, 10, "ftyp moov "));
    size_t at = starts[0];
    int pictures = 0;
    while (at + 5 < starts[1] && (uint8_t)m[at + 4] == 0x65) { at += 4 + rd(m, at); pictures++; }
    check("the pictures lie where the file says, one after the other", pictures == blackvideo::kFrames && at == starts[1]);
    check("the sound comes after them, up to the end", m.size() == starts[1] + sizeof blackvideo::kNothing * blackvideo::kQuiet && !memcmp(&m[starts[1]], blackvideo::kNothing, 4));
    bool clean = true;                      // no start code by accident inside a unit
    for (size_t i = starts[0]; i + 3 < starts[1]; i++) if (!m[i] && !m[i + 1] && (uint8_t)m[i + 2] == 3 && (uint8_t)m[i + 3] > 3) clean = false;
    check("a 3 is put in only where one is due", clean);
    check("base64", blackvideo::base64("M") == "TQ==" && blackvideo::base64("Ma") == "TWE=" && blackvideo::base64("Man") == "TWFu");
    if (argc > 1) if (FILE* f = fopen(argv[1], "wb")) { fwrite(m.data(), 1, m.size(), f); fclose(f); }
    printf("%d of %d ok\n", s_all - s_bad, s_all);
    return s_bad ? 1 : 0;
}
