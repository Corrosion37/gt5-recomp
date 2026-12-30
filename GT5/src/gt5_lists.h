// gt5_lists.h - mods/pictures.pak: the game's own small pictures as they are on the player's disc, for the launcher's
// windows (share_docs/launcher/app/GamePics.cs reads them). Written by the game on the player's PC (gt5_volread.cpp);
// nothing of it is ever in a release.
//   "car/<label>_<colour>"  a photo of each car in each of its colours, 192x108
//   "map/<track>"           a map of each track, 192x108
//   "photo/<track>"         a photo of each track, 680x320
//   "text/events"           the names of the A-Spec events, UTF-8: a line each, one column a language
// Layout: "G5PK", u32 the number of pictures, u32 the size of the list (both little-endian), the pictures one after
// another, and at the end the list: "# <which game files they are from>", then "<name>\t<where>\t<size>" a line.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>

struct Gt5PicturePak {
    FILE* f = nullptr;
    std::string list;
    uint64_t at = 12;
    uint32_t count = 0;
    bool good = false;

    bool open(const char* path, const std::string& from)
    {
        f = fopen(path, "wb");
        if (!f) return false;
        const unsigned char head[12] = {};   // filled in last: a file cut short is no pack
        list = "# " + from + "\n";
        good = fwrite(head, 1, 12, f) == 12;
        return good;
    }
    bool add(const std::string& name, const void* data, uint32_t size)
    {
        if (!good || fwrite(data, 1, size, f) != size) return good = false;
        list += name + "\t" + std::to_string(at) + "\t" + std::to_string(size) + "\n";
        at += size;
        count++;
        return true;
    }
    bool close()
    {
        if (!f) return false;
        const uint32_t n = (uint32_t)list.size();
        unsigned char head[12] = {'G', '5', 'P', 'K'};
        for (int k = 0; k < 4; k++) { head[4 + k] = (unsigned char)(count >> (8 * k)); head[8 + k] = (unsigned char)(n >> (8 * k)); }
        good = good && fwrite(list.data(), 1, n, f) == n && fseek(f, 0, SEEK_SET) == 0 && fwrite(head, 1, 12, f) == 12;
        if (fclose(f) != 0) good = false;
        f = nullptr;
        return good;
    }
    // Which game files a pack is from; "" when it isn't there or was cut short.
    static std::string from_of(const char* path)
    {
        std::string line;
        FILE* f = fopen(path, "rb");
        if (!f) return line;
        unsigned char h[12];
        if (fread(h, 1, 12, f) == 12 && !memcmp(h, "G5PK", 4)) {
            const uint32_t size = h[8] | h[9] << 8 | h[10] << 16 | (uint32_t)h[11] << 24;
            char b[700];
            if (size && size < (4u << 20) && fseek(f, -(long)size, SEEK_END) == 0) {
                const size_t n = fread(b, 1, size < sizeof b ? size : sizeof b, f);
                const char* e = (const char*)memchr(b, '\n', n);
                if (e && n > 2 && b[0] == '#') line.assign(b + 2, e - b - 2);
            }
        }
        fclose(f);
        return line;
    }
};
