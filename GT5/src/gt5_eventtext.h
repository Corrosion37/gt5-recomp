// The text of a race event file (textdata/gt5/<folder>/<file>.xml) as the game holds it in its own buffer: what the
// files that change numbers in it share (gt5_modevents.cpp, gt5_endurance.cpp).
#pragma once
#include <stddef.h>

#include <string>
#include <string_view>

namespace gt5event {

inline bool blank(char c) { return c == ' ' || c == '\t'; }

// Back to the size the game knows (n): spaces come out of (or go into) the indentation of the lines. Returns how many
// bytes too long the text still is (0: it fits; else `out` is as it was).
inline size_t fit(std::string& out, size_t n)
{
    if (out.size() > n) {
        size_t excess = out.size() - n;
        std::string fit;
        fit.reserve(out.size());
        bool line_start = false;
        for (size_t k = 0; k < out.size(); k++) {
            const char c = out[k];
            if (line_start && excess && blank(c)) { excess--; continue; }
            if (!blank(c)) line_start = c == '\n';
            fit += c;
        }
        if (excess) return excess;
        out.swap(fit);
    } else if (out.size() < n) {
        const size_t pad = n - out.size();
        const size_t nl = out.find('\n');
        if (nl == std::string::npos) out.append(pad, ' ');
        else out.insert(nl + 1, pad, ' ');
    }
    return 0;
}

// The value of the first <tag value="..."> (or another attribute) in s: where it is and its text. False: not there.
struct Value { size_t at = 0; std::string_view text; };
inline bool value(std::string_view s, const char* tag, Value* out, const char* attribute = "value")
{
    const std::string key = std::string("<") + tag + " " + attribute + "=\"";
    const size_t p = s.find(key);
    if (p == std::string_view::npos) return false;
    const size_t a = p + key.size(), b = s.find('"', a);
    if (b == std::string_view::npos || b - a > 63) return false;
    *out = Value{a, s.substr(a, b - a)};
    return true;
}

}  // namespace gt5event
