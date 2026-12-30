// gt5_rec_dx12.h - [rec] the video recorder: the finished picture (Direct3D 12) while a recording runs, one
// folder per recording, handed on by a thread of its own. The picture is the one the window gets, at the window
// picture's own size, with the colour look and without the port's menu and notices, as the screenshot key's is
// (gt5_shot_dx12.cpp). Used by gt5_menu_dx12.cpp only; nothing here knows the menu.
//
// Where the pictures and the game's sound go: into the install's own FFmpeg, which writes <folder>\<folder name>.mp4 as
// the recording runs (the "video" way); or, with no FFmpeg found or GT5_REC_CODEC=png, <folder>\frame_NNNNNN.png and
// sound.wav for GT5\scripts\encode_replays.ps1 (the "pictures" way). Either way the video runs in real time.
#pragma once
#include <d3d12.h>

namespace gt5rec {

struct Stats {
    unsigned frames;      // pictures handed on (to the video, or as files)
    unsigned dropped;     // ticks of the frame rate that show the previous picture again (the game drew slower,
                          // or the writing fell behind)
    unsigned failed;      // pictures it could not write
    double seconds;       // from the start to the stop
    unsigned width, height;
    bool video;           // the recording goes to a video file (false: PNG pictures)
};

// A recording runs: the key asks, and the renderer's next picture takes it up (gt5_menu_dx12.cpp). All of these
// are the window's thread, except stats() and folder().
bool start(const wchar_t* root, unsigned fps);   // <root>\<date>_<time> is made; false: it could not be
void stop();                                    // no more pictures are taken; the thread finishes the rest
void shutdown();                                // stop(), then the thread is waited for (the game ends)

// While the in-game menu is open the recording stands still: no pictures, no sound, and afterwards it goes on as if the
// time between hadn't been. Stopped meanwhile, it ends where the menu opened.
void hold(bool on);

bool running();                                 // a recording is under way
bool saving();                                  // the last recording's video is still being finished: start() says no
bool disk_full();                               // under 1 GB free: no pictures are taken until there is room
// Records the copy of back_buffer (in `state`, and left in it) into a read-back buffer of its own, on l, when
// the next tick of the frame rate is due. False: nothing was recorded (not time yet, every buffer still in the
// thread's hands, a format this does not know, no memory, the disk nearly full).
// part_w x part_h: only that much of it, from the top left corner (0: all).
bool record(ID3D12Device* dev, ID3D12GraphicsCommandList* l, ID3D12Resource* back_buffer, D3D12_RESOURCE_STATES state,
            unsigned part_w = 0, unsigned part_h = 0);
// After the list with record() was executed and `fence` was told to reach `value` behind it: the picture is
// queued for its thread, which waits for the GPU, reads the buffer and hands the picture on.
void submitted(ID3D12Fence* fence, UINT64 value);
// The record() could not be sent after all: its buffer is given back to the pool.
void cancel();

// For another renderer (gt5_rec_vk.cpp), which copies the picture into memory of its own:
// due(): the tick of the frame rate a picture is wanted for now, 0 = none (not time yet, no recording, the disk nearly full).
// hand_over(): that picture. ready() is asked from the recorder's thread, 1 = the memory can be read, 0 = not yet, below 0 =
// never; give_back() when the picture has been read, or given up.
struct Memory {
    const unsigned char* px;
    unsigned w, h, pitch;
    bool bgra;
    int (*ready)(void* user);
    void (*give_back)(void* user);
    void* user;
};
unsigned due();
void hand_over(unsigned tick, const Memory& m);

// [highlights] The ring: a recording without a file. The last seconds of picture and sound stay in memory, compressed by the
// graphics card's own encoder; pieces are cut out of it (gt5_highlights.cpp). start_ring: work = the folder the pieces go to, lines =
// how high its pictures are at most (made smaller on the card). False: not now, or ring_failed(): never here. stop() ends it.
bool start_ring(const wchar_t* work, unsigned fps, unsigned lines);
bool ring();                                    // the recording under way, or the last one, is a ring
bool ring_failed();                             // no encoder of the card takes the pictures, or there is no FFmpeg
unsigned lines();                               // the ring's, 0 = pictures as they are
double clock();                                 // the recording's own time now, seconds; below 0: none runs, or it stands still
// The piece from a to b (the recording's time) of the ring, or of a video being written. The answer comes once it has been recorded, from
// a thread of the recorder's: a ring's piece is a file of its own (to = 0: all of it), of a video it is the video's file, from .. to seconds.
struct Piece { unsigned id; bool ok; const wchar_t* file; double from, to; };
void on_piece(void (*fn)(const Piece&));
void cut(double a, double b, unsigned id);
unsigned session();                             // counts the recordings begun, rings too: each has a clock() of its own
// A piece as a file of its own (nothing is encoded again; from, to = 0: all of src). Waits for FFmpeg: not on the game's threads.
bool copy_piece(const wchar_t* src, double from, double to, const wchar_t* out);

Stats stats();                                  // what has been handed on so far; 0s before any
const wchar_t* folder();                        // the recording's folder ("" when none was made)

}  // namespace gt5rec
