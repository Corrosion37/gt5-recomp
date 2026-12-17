// gt5_photo_dx12.h - [photo] Photo Mode's work on the finished picture (Direct3D 12): the pictures of a photo
// are added up in light, the average so far is shown in their place while it grows, and the finished photo is
// read back for the files. Used by gt5_menu_dx12.cpp only; what to do each frame comes from gt5_photo.cpp.
#pragma once
#include <d3d12.h>
#include <stddef.h>

namespace gt5photogpu {

struct Frame {
    bool accumulate = false;   // this picture is one of the photo's: added in with `weight` (1 / how many so far)
    float weight = 1.0f;
    bool preview = false;      // the average so far replaces the picture on the screen
    bool save = false;         // the average is read back (submitted() hands it over)
    float crop[4] = {0, 0, 0, 0};   // the preview's crop guide in pixels (left, top, right, bottom); all 0: none
};

bool init(ID3D12Device* dev);   // false: no photos in this run (the log says why)
void shutdown();                // the caller has let the GPU finish

// The back buffer's format is one this reads (8 bits a colour); false and *why otherwise.
bool format_ok(DXGI_FORMAT f, const char** why);

// Records the frame's work on l. *state: the back buffer's state before, and after (RENDER_TARGET once
// anything was drawn into it). false: nothing recorded (a format it doesn't read, no memory: the log says so
// once), *state unchanged.
bool record(ID3D12Device* dev, ID3D12GraphicsCommandList* l, ID3D12Resource* back_buffer, D3D12_CPU_DESCRIPTOR_HANDLE rtv,
            DXGI_FORMAT view_format, D3D12_RESOURCE_STATES* state, const Frame& f);

// The finished photo: rows of red, green, blue, alpha floats in light (not the screen's curve), `pitch`
// floats from one row to the next. Called on a thread of its own; the rows are gone when it returns.
typedef void (*Done)(const float* rgba, unsigned w, unsigned h, size_t pitch);

// After the list with a save was sent and `fence` was told to reach `value` behind it. done(nullptr, 0, 0, 0)
// when the picture could not be read.
void submitted(ID3D12Fence* fence, UINT64 value, Done done);
void cancel();                  // the list with a save could not be sent
bool busy();                    // a photo is being read or written: no new save until it is done
bool save_pending();            // record() recorded a save that submitted() or cancel() hasn't taken yet

// Nothing of Photo Mode for a while: the big textures go (a few frames later, as lists may still use them).
void idle();

}  // namespace gt5photogpu
