// gt5_look_dx12.h - [look] the colour look: one pass over the finished picture (Direct3D 12), before the
// in-game menu is laid over it. Off unless the player asks for a look (GT5_LOOK and the GT5_LOOK_* settings,
// read by gt5_look_files.cpp for gt5_menu.cpp). Used by gt5_menu_dx12.cpp only; nothing here knows the menu.
#pragma once
#if defined(_WIN32) && !defined(GT5_MENU_SDL)
#include <d3d12.h>
#endif
#include <vector>

namespace gt5look {

// The look's numbers. The first eight are the first pass's; [looks2] added the rest (job wlook, 17 Dec).
struct Params {
    float bright;      // added at the end, 0 = nothing
    float contrast;    // around mid grey, 1 = nothing
    float sat;         // 0 = black and white, 1 = nothing
    float gamma;       // exponent on the result, 1 = nothing
    float gain[3];     // red, green, blue: 1 = nothing (warmth is red up, blue down)
    float rows;        // the old-console picture: how many lines the picture is cut into, 0 = nothing
    // [looks2]
    float grain;       // film grain: the noise's size (0..0.1 of full white), 0 = none; new each frame
    float vignette;    // how much darker the corners get (0..0.7), 0 = none
    float sharpen;     // 0 = none .. 1 = strong (limited by the pixel's neighbours: no bright or dark rims)
    float lut_mix;     // the player's own .cube colour table: 0 = not used, 1 = all of it (needs lut_set)
};

#if defined(_WIN32) && !defined(GT5_MENU_SDL)
bool init(ID3D12Device* dev);    // false: no look in this run
void shutdown();                 // the caller has let the GPU finish
void presenter_thread();         // [fglook] the calling thread is frame generation's presenter: init(), record() and own_sent() are its own

// The picture in back_buffer (in the PRESENT state) is replaced by the same picture with the look, drawn
// through rtv (a view of it in view_format). True: done, back_buffer is left in the RENDER_TARGET state and
// the list's descriptor heap, root signature, pipeline, viewport and target are the look's. False: nothing
// was recorded and back_buffer is still in the PRESENT state.
bool record(ID3D12GraphicsCommandList* l, ID3D12Resource* back_buffer, D3D12_CPU_DESCRIPTOR_HANDLE rtv,
            DXGI_FORMAT view_format, const Params& p);

// [own] The look without that copy: two pictures of the window's size that are ours. The renderer draws the frame into the first,
// the look goes from there into the second, and own_show draws the finished one into the window. No copy of the window's buffer is
// needed. Both rest in the PRESENT state.
// own_picture: the first one and a target view of it, made when needed. False: not here, take the back buffer and record().
// own_look: *pic (the first one) and *rtv become the second one's, with the look, in the RENDER_TARGET state. False: nothing done.
// own_show: pic, one of the two, in `state`, is drawn into the back buffer (in the PRESENT state, and left in it).
bool own_picture(unsigned w, unsigned h, DXGI_FORMAT view_format, ID3D12Resource** pic, D3D12_CPU_DESCRIPTOR_HANDLE* rtv);
bool own_look(ID3D12GraphicsCommandList* l, const Params& p, ID3D12Resource** pic, D3D12_CPU_DESCRIPTOR_HANDLE* rtv);
bool own_show(ID3D12GraphicsCommandList* l, ID3D12Resource* pic, D3D12_RESOURCE_STATES state, ID3D12Resource* back_buffer,
              D3D12_CPU_DESCRIPTOR_HANDLE rtv);
// [look-check] A look's first frames are looked at: a few pixels of the frame and of the frame with the look come back from the card, and
// a shader that makes the picture black (#231) is left for another one, at last for no look at all. own_sent: the caller's list is on its
// way, and fence will reach value after it (null: the list was not sent).
// usable: false when no look can be drawn in this run (any more).
void own_sent(ID3D12Fence* fence, UINT64 value);
void own_file();                 // after own_look(): its picture goes into a file, no window gets it
bool usable();
#endif

// The player's settings as the shader's numbers: GT5_LOOK ("", vivid, warm, cool, soft, mono, and since [looks2]
// film, dramatic, faded, vintage, bleach), then on top of it Colour (percent, 100 = as it is, 0..200), Contrast
// (percent, 50..150), Brightness and Warmth (-20..20, 0 = as it is). The [looks2] numbers are set to none.
// True: the picture changes, so the pass is worth running.
bool from_settings(const char* look, double colour_pct, double contrast_pct, double bright, double warmth, Params* out);

// The same arithmetic as the pixel shader, on one colour (0..1 each): the test's reference.
void model(const Params& p, const float in[3], float out[3]);

// The old-console picture (GT5_LOOK_PIXELS: 480, 360, 240, 144; anything else = off) into p->rows. With it
// the picture is cut into square blocks, one colour each (the pixel in the block's middle, so edges shimmer
// as they did), and the colour is cut to 32 steps a channel with a 4x4 ordered dither. Only a look: the
// game draws what it drew. True: on.
bool pixels_from_setting(const char* rows, Params* p);

// The test's reference for it. The block size in pixels for a picture `height` high (1 = no blocks);
// the pixel a block at (x, y) takes its colour from, in a picture w x h; and the colour after the 32 steps
// (c is what model() gave) for the pixel at (x, y).
unsigned block_size(const Params& p, unsigned height);
void block_source(unsigned block, unsigned x, unsigned y, unsigned w, unsigned h, unsigned* sx, unsigned* sy);
void block_colour(unsigned block, unsigned x, unsigned y, const float c[3], float out[3]);

// ---- [looks2] ----
// The player's .cube colour table: n x n x n colours (red fastest, as in the file), 0..1 each; n 2..64. A copy is
// taken; the next record() sends it to the card. rgb = nullptr or n = 0: no table. Any thread.
void lut_set(const float* rgb, unsigned n);
unsigned lut_size();             // the table in use or on its way (0 = none)
// For a renderer: the table when it is another one than `have` (a lut_take's *gen, 0 at the start). False: nothing new.
bool lut_take(unsigned have, std::vector<float>* rgb, unsigned* n, unsigned* gen);

// The test's references, in the shader's order: sharpen (the pixel c and its four neighbours up, down, left,
// right) before the colour; then after model() the table (lut: n^3 colours as lut_set takes them, nullptr = none),
// the vignette (pixel x, y of a picture w x h) and the grain (frame = record()'s count of frames).
void sharpen_model(const Params& p, const float c[3], const float nb[4][3], float out[3]);
void lut_model(const float* lut, unsigned n, float mix, const float in[3], float out[3]);
float vignette_model(const Params& p, unsigned x, unsigned y, unsigned w, unsigned h);   // the factor, 1 = nothing
float grain_model(const Params& p, unsigned x, unsigned y, unsigned frame);              // added to each channel

}  // namespace gt5look
