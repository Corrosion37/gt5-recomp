// gt5_rec_ring.h - [highlights] the last seconds of a race, compressed, in memory: FFmpeg writes an MPEG transport stream into a
// pipe, and this keeps its newest part and cuts pieces out of it. No Windows here: linux/test_moments.cpp takes it in as it is.
//
// A transport stream is packets of 188 bytes. It can be cut in front of any key frame (FFmpeg marks those: random access), as long
// as the two tables that say what is in the stream (PAT, PMT) stand in front. The times are the video's own (90 kHz).
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <vector>

namespace gt5rec {

class TsRing {
public:
    explicit TsRing(double seconds = 28.0, size_t most_bytes = (size_t)160 << 20) : keep_(seconds), most_(most_bytes) {}

    void push(const uint8_t* p, size_t n)
    {
        got_ += n;
        while (n) {
            if (have_ == 0 && *p != 0x47) { p++; n--; continue; }        // out of step (it never is): the next packet's first byte
            const size_t k = n < 188 - have_ ? n : 188 - have_;
            memcpy(pack_ + have_, p, k);
            have_ += k; p += k; n -= k;
            if (have_ == 188) { have_ = 0; packet(pack_); }
        }
    }
    uint64_t got() const { return got_; }                                // bytes so far
    double newest() const { return newest_; }                            // the last picture's time, below 0: none yet
    double oldest() const { return part_.empty() ? -1.0 : part_.front().t; }
    size_t bytes() const { return bytes_; }

    // From the key frame at or before a (or the oldest there is) to the first one at or after b. Empty: nothing of it is there.
    bool cut(double a, double b, std::vector<uint8_t>* out, double* from = nullptr) const
    {
        out->clear();
        size_t i = 0, e;
        while (i + 1 < part_.size() && part_[i + 1].t <= a + 0.001) i++;
        for (e = i; e < part_.size() && part_[e].t < b - 0.001;) e++;
        if (e <= i || part_[e - 1].t + 1.5 < a) return false;
        out->insert(out->end(), tables_.begin(), tables_.end());
        for (size_t k = i; k < e; k++) out->insert(out->end(), part_[k].d.begin(), part_[k].d.end());
        if (from) *from = part_[i].t;
        return true;
    }

private:
    struct Part { double t; std::vector<uint8_t> d; };                   // from one key frame to the next
    std::deque<Part> part_;
    std::vector<uint8_t> tables_;                                        // the first PAT and PMT
    uint8_t pack_[188] = {};
    size_t have_ = 0, bytes_ = 0;
    uint64_t got_ = 0;
    double keep_;
    size_t most_;
    double newest_ = -1.0;
    int pmt_ = -1, video_ = -1;
    bool pat_in_ = false, pmt_in_ = false;
    uint64_t last_pts_ = 0, turns_ = 0;                                  // the clock starts again after 26 hours
    bool any_ = false;

    void packet(const uint8_t* p)
    {
        const int pid = (p[1] & 0x1F) << 8 | p[2];
        const bool start = (p[1] & 0x40) != 0, field = (p[3] & 0x20) != 0, load = (p[3] & 0x10) != 0;
        size_t at = 4;
        const bool key = field && p[4] > 0 && (p[5] & 0x40) != 0;
        if (field) at += 1 + (size_t)p[4];
        if (pid == 0) {
            if (start && load && at + 1 + p[at] + 12 < 188) {
                const uint8_t* s = p + at + 1 + p[at];
                if (s[0] == 0 && pmt_ < 0) pmt_ = (s[10] & 0x1F) << 8 | s[11];
            }
            if (!pat_in_) { tables_.insert(tables_.end(), p, p + 188); pat_in_ = true; }
        } else if (pid == pmt_ && !pmt_in_) { tables_.insert(tables_.end(), p, p + 188); pmt_in_ = true; }
        if (start && load && at + 14 <= 188 && p[at] == 0 && p[at + 1] == 0 && p[at + 2] == 1 && (p[at + 3] & 0xF0) == 0xE0) {
            if (video_ < 0) video_ = pid;
            if (pid == video_ && (p[at + 7] & 0x80)) {
                const uint8_t* q = p + at + 9;
                const uint64_t pts = (uint64_t)(q[0] >> 1 & 7) << 30 | (uint64_t)q[1] << 22 | (uint64_t)(q[2] >> 1) << 15 | (uint64_t)q[3] << 7 | q[4] >> 1;
                if (any_ && pts + (1ull << 32) < last_pts_) turns_++;
                last_pts_ = pts; any_ = true;
                newest_ = (double)(pts + (turns_ << 33)) / 90000.0;
                if (key) {
                    part_.push_back(Part{newest_, {}});
                    while (part_.size() > 2 && (part_[1].t < newest_ - keep_ || bytes_ > most_)) { bytes_ -= part_.front().d.size(); part_.pop_front(); }
                }
            }
        }
        if (part_.empty()) return;
        part_.back().d.insert(part_.back().d.end(), p, p + 188);
        bytes_ += 188;
    }
};

}  // namespace gt5rec
