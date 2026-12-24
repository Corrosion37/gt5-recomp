// gt5_shot_dx12.h - [shot] the screenshot key: the finished picture (Direct3D 12) as a PNG file. The picture
// is the one the window gets, at the window picture's own size, with the colour look and without the port's
// menu and notices, which are laid over it afterwards. Used by gt5_menu_dx12.cpp only; nothing here knows
// the menu.
#pragma once
#include <d3d12.h>

namespace gt5shot {

// A picture is being copied or written: a new one waits for the next press.
bool busy();

// Records the copy of back_buffer (in `state`, and left in it) into a buffer of its own, on l. False:
// nothing was recorded (a picture is still being written, a format this does not know, no memory).
bool record(ID3D12Device* dev, ID3D12GraphicsCommandList* l, ID3D12Resource* back_buffer, D3D12_RESOURCE_STATES state,
            unsigned part_w = 0, unsigned part_h = 0);

// After the list with record() was executed and `fence` was told to reach `value` behind it: a thread of its
// own waits for the GPU, writes <folder>\GT5_<date>_<time>.png (nothing is overwritten) and calls done with
// the file's name (UTF-8), or with NULL when it could not be written. done runs on that thread.
void submitted(ID3D12Fence* fence, UINT64 value, const wchar_t* folder, void (*done)(const char* name));

// The record() could not be sent after all: its buffer is given back.
void cancel();

// Waits for a picture being written. The caller has let the GPU finish.
void shutdown();

}  // namespace gt5shot
