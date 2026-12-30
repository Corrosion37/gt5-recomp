// gt5_black_video.h - four seconds of black, 320 x 192, and of silence, as an MP4 file made here. The phone dashboard plays it: a phone
// keeps its screen on while a video runs (an iPhone only for one with a sound track), and a page on a home network's address may not ask
// for that in any other way.
//
// Every picture is the same H.264 key picture: the first block says "black" outright (I_PCM), each of the others takes the colour of its
// neighbours and adds nothing. The sound is AAC, the same four bytes of nothing over and over. No game and no files in here;
// linux/test_black_video.cpp writes one out.
#pragma once

#include <stdint.h>

#include <initializer_list>
#include <string>

namespace blackvideo {

const int kWide = 20, kHigh = 12;        // in blocks of 16 x 16
const int kFrames = 8, kRate = 2;        // 4 seconds
const int kHz = 8000, kQuiet = 32;       // the sound: 32 pieces of 1024 samples
const char kNothing[4] = {0x01, 0x18, 0x20, 0x07};

struct Bits {
    std::string b;
    int n = 0;
    void put(uint32_t v, int bits)
    {
        for (int i = bits - 1; i >= 0; i--) {
            if (n % 8 == 0) b.push_back(0);
            if (v >> i & 1) b.back() = (char)(b.back() | 0x80 >> n % 8);
            n++;
        }
    }
    void ue(uint32_t v)                  // the standard's Exp-Golomb number
    {
        int l = 0;
        while ((v + 1) >> (l + 1)) l++;
        put(0, l);
        put(v + 1, l + 1);
    }
    void end() { put(1, 1); while (n % 8) put(0, 1); }
};

// One unit of the stream: its kind, then its bytes with a 3 put in wherever two zeros would come before a 0 to 3.
inline std::string unit(int kind, const Bits& x)
{
    std::string o(1, (char)kind);
    int zeros = 0;
    for (const char c : x.b) {
        if (zeros == 2 && (uint8_t)c <= 3) { o.push_back(3); zeros = 0; }
        o.push_back(c);
        zeros = c ? 0 : zeros + 1;
    }
    return o;
}

inline std::string sps()
{
    Bits x;
    x.put(66, 8); x.put(0xC0, 8); x.put(20, 8);          // Constrained Baseline, level 2.0
    x.ue(0); x.ue(0); x.ue(2); x.ue(0); x.put(0, 1);     // id, frame numbers of 4 bits, order = decoding order, no reference pictures
    x.ue(kWide - 1); x.ue(kHigh - 1);
    x.put(1, 1); x.put(1, 1); x.put(0, 1); x.put(0, 1);  // whole frames, 8x8 inference, no cropping, nothing more
    x.end();
    return unit(0x67, x);
}

inline std::string pps()
{
    Bits x;
    x.ue(0); x.ue(0); x.put(0, 1); x.put(0, 1); x.ue(0); x.ue(0); x.ue(0); x.put(0, 1); x.put(0, 2);
    x.ue(0); x.ue(0); x.ue(0);                           // quantisers 26, no chroma offset (se(0) is ue(0))
    x.put(1, 1); x.put(0, 1); x.put(0, 1);               // the slice says whether edges are smoothed
    x.end();
    return unit(0x68, x);
}

inline std::string picture(int number)
{
    Bits x;
    x.ue(0); x.ue(7); x.ue(0); x.put(0, 4); x.ue((uint32_t)(number & 1));   // from block 0, all of it intra, two in a row have another id
    x.put(0, 1); x.put(0, 1); x.ue(0); x.ue(1);                             // no long-term picture, quantiser as it is, no smoothing
    for (int i = 0; i < kWide * kHigh; i++) {
        if (i == 0) {
            x.ue(25);
            while (x.n % 8) x.put(0, 1);
            for (int k = 0; k < 256; k++) x.put(16, 8);
            for (int k = 0; k < 128; k++) x.put(128, 8);
            continue;
        }
        x.ue(3); x.ue(0); x.ue(0);                                          // 16x16 from the neighbours' average, colour too, same quantiser
        if (i == 1 || i == kWide) x.put(3, 6); else x.put(1, 1);            // "nothing to add", as written beside block 0 and elsewhere
    }
    x.end();
    return unit(0x65, x);
}

inline std::string n32(uint32_t v) { return {(char)(v >> 24), (char)(v >> 16), (char)(v >> 8), (char)v}; }
inline std::string n16(uint32_t v) { return {(char)(v >> 8), (char)v}; }
inline std::string words(std::initializer_list<uint32_t> l) { std::string s; for (const uint32_t v : l) s += n32(v); return s; }
inline std::string box(const char* name, const std::string& in) { return n32((uint32_t)in.size() + 8) + name + in; }

inline std::string mp4()
{
    const std::string s = sps(), p = pps();
    std::string data, sizes;             // the pictures, then the sound
    for (int i = 0; i < kFrames; i++) {
        const std::string u = picture(i), one = n32((uint32_t)u.size()) + u;
        data += one;
        sizes += n32((uint32_t)one.size());
    }
    const uint32_t seen = (uint32_t)data.size(), w = kWide * 16, h = kHigh * 16, ms = 1000u * kFrames / kRate;
    for (int i = 0; i < kQuiet; i++) data.append(kNothing, sizeof kNothing);
    const std::string turn = words({0x10000, 0, 0, 0, 0x10000, 0, 0, 0, 0x40000000});
    const std::string avcc = std::string("\1", 1) + s.substr(1, 3) + "\xFF\xE1" + n16((uint32_t)s.size()) + s + "\1" + n16((uint32_t)p.size()) + p;
    const std::string avc1 = box("avc1", words({0, 1, 0, 0, 0, 0}) + n16(w) + n16(h) + words({0x480000, 0x480000, 0}) + n16(1) + std::string(32, '\0') + n16(24)
                                 + "\xFF\xFF" + box("avcC", avcc));
    // what the sound is: AAC-LC, 8000 a second, one channel
    const std::string esds = box("esds", n32(0) + "\x03\x19" + n16(1) + std::string(1, '\0') + "\x04\x11\x40\x15" + std::string(3, '\0') + words({288, 288})
                                 + "\x05\x02\x15\x88" + "\x06\x01\x02");
    const std::string mp4a = box("mp4a", words({0, 1, 0, 0}) + n16(1) + n16(16) + n32(0) + words({(uint32_t)kHz << 16}) + esds);

    // One track. head: its media's header, one: how long a piece takes in units of `scale` a second.
    const auto track = [&](uint32_t id, const char* kind, const std::string& head, const std::string& what, uint32_t scale, uint32_t count, uint32_t one,
                           const std::string& size, uint32_t at, uint32_t loud, uint32_t tw, uint32_t th) {
        const std::string stbl = box("stsd", words({0, 1}) + what) + box("stts", words({0, 1, count, one})) + box("stsc", words({0, 1, 1, count, 1}))
                                 + box("stsz", size) + box("stco", words({0, 1, at}));
        const std::string minf = head + box("dinf", box("dref", words({0, 1}) + box("url ", n32(1)))) + box("stbl", stbl);
        const std::string mdia = box("mdhd", words({0, 0, 0, scale, count * one}) + n16(0x55C4) + n16(0))
                                 + box("hdlr", words({0, 0}) + kind + words({0, 0, 0}) + std::string("-", 2)) + box("minf", minf);
        return box("trak", box("tkhd", words({3, 0, 0, id, 0, count * one * 1000u / scale, 0, 0, 0, loud}) + turn + words({tw << 16, th << 16})) + box("mdia", mdia));
    };
    const std::string ftyp = box("ftyp", std::string("isom") + n32(0x200) + "isomiso2avc1mp41");
    const auto moov = [&](uint32_t at) {
        return box("moov", box("mvhd", words({0, 0, 0, 1000, ms, 0x10000, 0x1000000, 0, 0}) + turn + words({0, 0, 0, 0, 0, 0, 3}))
                               + track(1, "vide", box("vmhd", words({1, 0, 0})), avc1, 1000, (uint32_t)kFrames, 1000u / kRate,
                                       words({0, 0, (uint32_t)kFrames}) + sizes, at, 0, w, h)
                               + track(2, "soun", box("smhd", words({0, 0})), mp4a, (uint32_t)kHz, (uint32_t)kQuiet, 1024,
                                       words({0, (uint32_t)sizeof kNothing, (uint32_t)kQuiet}), at + seen, 0x1000000, 0, 0));
    };
    const std::string head = moov(0);
    return ftyp + moov((uint32_t)(ftyp.size() + head.size() + 8)) + box("mdat", data);
}

inline std::string base64(const std::string& s)
{
    static const char abc[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string o;
    for (size_t i = 0; i < s.size(); i += 3) {
        const uint32_t a = (uint8_t)s[i], b = i + 1 < s.size() ? (uint8_t)s[i + 1] : 0, c = i + 2 < s.size() ? (uint8_t)s[i + 2] : 0, v = a << 16 | b << 8 | c;
        o += abc[v >> 18];
        o += abc[v >> 12 & 63];
        o += i + 1 < s.size() ? abc[v >> 6 & 63] : '=';
        o += i + 2 < s.size() ? abc[v & 63] : '=';
    }
    return o;
}

}  // namespace blackvideo
