// gt5_rec_mux.h - [rec] what the video recorder (gt5_rec_dx12.cpp) sends FFmpeg, and the times in it. No Windows here: the
// stand-alone test (wip_v0102/deck1221/def/rec) takes it in as it is.
//
//   Mux     one Matroska stream through one pipe: the plain pictures and the game's sound (48 kHz stereo float), every piece
//           with its own time. FFmpeg makes the constant frame rate from the times by itself, so a tick without a picture
//           costs no second copy through the pipe, and a PC that can't keep up loses pictures, never time.
//   Sound   from the sound thread to the recorder's: a ring of 21 seconds. The sound thread only copies a block into it.
//   Clock   when a block is heard, evened out: the sound device takes its data 10 ms at a time, so each block's own figure
//           is a few ms off one way or the other.
//   Ticks   which tick of the frame rate a picture belongs to.
//   Cuts    more than 10 seconds without a picture (a minimized window) are cut out of pictures and sound alike.
#pragma once

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

namespace gt5rec {

class Mux {
public:
    typedef std::vector<uint8_t> Bytes;

    static void begin(Bytes& o, unsigned w, unsigned h, unsigned fps, bool sound)   // pictures as I420 (gt5_rec_yuv.h)
    {
        Bytes b;
        num(b, 0x4286, 1); num(b, 0x42F7, 1); num(b, 0x42F2, 4); num(b, 0x42F3, 8);
        str(b, 0x4282, "matroska"); num(b, 0x4287, 4); num(b, 0x4285, 2);
        box(o, 0x1A45DFA3, b);
        id(o, 0x18538067);                               // Segment, of unknown size: a live stream
        o.push_back(0x01);
        for (int i = 0; i < 7; i++) o.push_back(0xFF);
        b.clear();
        num(b, 0x2AD7B1, kUnit); str(b, 0x4D80, "gt5"); str(b, 0x5741, "gt5");
        box(o, 0x1549A966, b);
        Bytes tracks, v;
        b.clear();
        num(b, 0xD7, 1); num(b, 0x73C5, 1); num(b, 0x83, 1); num(b, 0x9C, 0);
        num(b, 0x23E383, (1000000000u + fps / 2) / fps);
        str(b, 0x86, "V_" "UNCOMPRESSED");
        num(v, 0xB0, w); num(v, 0xBA, h); str(v, 0x2EB524, "I420");
        box(b, 0xE0, v);
        box(tracks, 0xAE, b);
        if (sound) {
            b.clear(); v.clear();
            num(b, 0xD7, 2); num(b, 0x73C5, 2); num(b, 0x83, 2); num(b, 0x9C, 0);
            str(b, 0x86, "A_PCM/FLOAT/IEEE");
            const double hz = 48000.0;
            uint64_t bits;
            memcpy(&bits, &hz, 8);
            id(v, 0xB5); size(v, 8);
            for (int i = 7; i >= 0; i--) v.push_back((uint8_t)(bits >> (8 * i)));
            num(v, 0x9F, 2); num(v, 0x6264, 32);
            box(b, 0xE1, v);
            box(tracks, 0xAE, b);
        }
        box(o, 0x1654AE6B, tracks);
    }
    // The front of a picture: its bytes follow. t in seconds.
    static void picture(Bytes& o, double t, size_t bytes) { block(o, 1, t, bytes); }
    static void sound(Bytes& o, double t, const float* stereo, unsigned frames)
    {
        const size_t n = (size_t)frames * 2 * sizeof(float);
        block(o, 2, t, n);
        const size_t at = o.size();
        o.resize(at + n);
        memcpy(o.data() + at, stereo, n);
    }

private:
    static constexpr unsigned kUnit = 10000;             // of the times, in ns: a hundredth of a millisecond
    static void id(Bytes& o, uint32_t v)
    {
        for (int i = 3; i >= 0; i--) if (v >> (8 * i)) o.push_back((uint8_t)(v >> (8 * i)));
    }
    static void size(Bytes& o, uint64_t n)
    {
        o.push_back(0x01);
        for (int i = 6; i >= 0; i--) o.push_back((uint8_t)(n >> (8 * i)));
    }
    static void box(Bytes& o, uint32_t i, const Bytes& b) { id(o, i); size(o, b.size()); o.insert(o.end(), b.begin(), b.end()); }
    static void str(Bytes& o, uint32_t i, const char* s) { id(o, i); size(o, strlen(s)); o.insert(o.end(), s, s + strlen(s)); }
    static void num(Bytes& o, uint32_t i, uint64_t v)
    {
        id(o, i);
        size(o, 8);
        for (int k = 7; k >= 0; k--) o.push_back((uint8_t)(v >> (8 * k)));
    }
    static void block(Bytes& o, unsigned track, double t, size_t bytes)
    {
        const uint64_t at = t > 0.0 ? (uint64_t)(t * 1e9 / kUnit + 0.5) : 0;
        id(o, 0x1F43B675);                               // a cluster for each: its own time, no reference to another
        size(o, (1 + 8 + 8) + (1 + 8) + 4 + bytes);
        num(o, 0xE7, at);
        id(o, 0xA3);
        size(o, 4 + bytes);
        o.push_back((uint8_t)(0x80 | track));
        o.push_back(0); o.push_back(0);
        o.push_back(0x80);
    }
};

// One writer (the sound thread), one reader (the recorder's thread).
class Sound {
public:
    static constexpr unsigned kFrames = 256, kPieces = 4096;
    struct Piece { double t; float s[kFrames * 2]; };

    bool open()
    {
        if (!p_) p_.reset(new (std::nothrow) Piece[kPieces]);
        r_.store(0); w_.store(0); lost_.store(0);
        on_.store(p_ != nullptr, std::memory_order_release);
        return p_ != nullptr;
    }
    void close() { on_.store(false, std::memory_order_release); }
    void push(const float* stereo, unsigned frames, double t)
    {
        if (!on_.load(std::memory_order_acquire) || frames != kFrames) return;
        const unsigned w = w_.load(std::memory_order_relaxed);
        if (w - r_.load(std::memory_order_acquire) >= kPieces) { lost_.fetch_add(1); return; }
        Piece& p = p_[w % kPieces];
        p.t = t;
        memcpy(p.s, stereo, sizeof p.s);
        w_.store(w + 1, std::memory_order_release);
    }
    const Piece* front() const
    {
        const unsigned r = r_.load(std::memory_order_relaxed);
        return r == w_.load(std::memory_order_acquire) ? nullptr : &p_[r % kPieces];
    }
    void pop() { r_.store(r_.load(std::memory_order_relaxed) + 1, std::memory_order_release); }
    unsigned lost() const { return lost_.load(); }

private:
    std::unique_ptr<Piece[]> p_;                         // kept between recordings: the sound thread may still look at it
    std::atomic<unsigned> r_{0}, w_{0}, lost_{0};
    std::atomic<bool> on_{false};
};

class Clock {
public:
    double at(double raw)
    {
        const double next = t_ + (double)Sound::kFrames / 48000.0, e = raw - next;
        // Far off once can be a thread that woke late; far off and staying there is a gap, or another device.
        far_ = std::fabs(e) > 0.060 ? far_ + 1 : 0;
        if (!going_ || far_ >= 4 || std::fabs(e) > 0.250) { going_ = true; far_ = 0; t_ = raw; }
        else t_ = next + (far_ ? 0.0 : e * 0.01);
        return t_;
    }

private:
    double t_ = 0.0;
    bool going_ = false;
    int far_ = 0;
};

// p: how many ticks have gone by since the start, a fraction. The first picture is tick 1. A picture a little early or late
// keeps its place in the row: the game's 60 pictures a second are not exactly 60, and never evenly spaced, and going by
// the clock alone would leave out one and show the next twice, again and again. 0: not this picture (the game draws more
// than are recorded).
inline unsigned tick_of(double p, unsigned last)
{
    if (!last) return 1;
    const double due = (double)last;                     // tick last + 1 is due at p = last
    if (p < due - 0.25) return 0;
    return p > due + 0.9 ? (unsigned)(p + 0.5) + 1 : last + 1;
}

class Cuts {
public:
    static constexpr double kMost = 10.0;                // seconds of one picture at a time
    // A picture at `t`, the one before it at `before` (below 0: none). Returns its time in the video.
    double picture(double t, double before)
    {
        if (before >= 0.0 && t - before > kMost) {
            from_ = before + kMost;
            to_ = t;
            was_ = cut_;
            cut_ += t - before - kMost;
        }
        return t - cut_;
    }
    // A sound at t, heard before the last picture() call's time. False: in a part that was cut out.
    bool sound(double t, double* at) const
    {
        if (t >= from_ && t < to_) return false;
        *at = t - (t < from_ ? was_ : cut_);
        return true;
    }

private:
    double from_ = -1.0, to_ = -1.0, was_ = 0.0, cut_ = 0.0;
};

// sound.wav beside a recording made of pictures: one unbroken row of samples, held to the times by silence or by leaving
// a little out when it is more than 20 ms off.
class Wav {
public:
    bool open(FILE* f) { f_ = f; n_ = 0; return f_ && head(); }
    void put(double t, const float* stereo)
    {
        if (!f_) return;
        long long at = (long long)(t * 48000.0 + 0.5);
        if (at + (long long)Sound::kFrames <= 0) return;
        if (at - n_ > 960) {
            static const float quiet[512] = {};
            for (long long k = at - n_; k > 0; k -= 256) { const long long m = k < 256 ? k : 256; fwrite(quiet, 8, (size_t)m, f_); n_ += m; }
        }
        if (n_ - at > 960) return;
        fwrite(stereo, 8, Sound::kFrames, f_);
        n_ += Sound::kFrames;
    }
    void close()
    {
        if (!f_) return;
        fseek(f_, 0, SEEK_SET);
        head();
        fclose(f_);
        f_ = nullptr;
    }
    bool is_open() const { return f_ != nullptr; }

private:
    FILE* f_ = nullptr;
    long long n_ = 0;
    bool head()
    {
        uint8_t h[44];
        const auto u32 = [&h](int at, uint32_t v) { for (int i = 0; i < 4; i++) h[at + i] = (uint8_t)(v >> (8 * i)); };
        const uint64_t all = (uint64_t)n_ * 8;
        const uint32_t bytes = all > 0xFFFFFF00u ? 0xFFFFFF00u : (uint32_t)all;
        memcpy(h, "RIFF", 4); u32(4, 36 + bytes); memcpy(h + 8, "WAVEfmt ", 8); u32(16, 16);
        h[20] = 3; h[21] = 0; h[22] = 2; h[23] = 0;      // float, stereo
        u32(24, 48000); u32(28, 48000 * 8);
        h[32] = 8; h[33] = 0; h[34] = 32; h[35] = 0;
        memcpy(h + 36, "data", 4); u32(40, bytes);
        return fwrite(h, 1, 44, f_) == 44;
    }
};

}  // namespace gt5rec
