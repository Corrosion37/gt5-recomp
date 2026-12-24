// gt5_shot_dx12.cpp - [shot] the screenshot key (see gt5_shot_dx12.h).
//
// The copy is one CopyTextureRegion of the back buffer into a read-back buffer made for this picture, on the
// list the menu's file sends anyway. Everything slow happens on a thread of its own: it waits for the GPU,
// reads the buffer, and writes the file (gt5_shot_file.cpp). The game's frame pays for the copy only.
#include "gt5_shot_dx12.h"
#include "gt5_shot_file.h"

#include <windows.h>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

namespace gt5shot {

namespace {

struct Shot {
    std::atomic<bool> busy{false};
    ID3D12Resource* buf = nullptr;                       // the read-back buffer of the picture in flight
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp = {};
    UINT64 total = 0;
    bool bgra = false;                                   // the back buffer's order of colours
    std::thread worker;
} s;

void trans(ID3D12GraphicsCommandList* l, ID3D12Resource* r, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to)
{
    if (from == to) return;
    D3D12_RESOURCE_BARRIER b = {};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = r;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore = from;
    b.Transition.StateAfter = to;
    l->ResourceBarrier(1, &b);
}

void run(ID3D12Resource* buf, D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp, UINT64 total, bool bgra, ID3D12Fence* fence,
         UINT64 value, std::wstring folder, void (*done)(const char*))
{
    const unsigned w = fp.Footprint.Width, h = fp.Footprint.Height;
    std::vector<uint8_t> bgr;
    bool ok = false;
    HANDLE ev = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (ev && fence && SUCCEEDED(fence->SetEventOnCompletion(value, ev)) && WaitForSingleObject(ev, 10000) == WAIT_OBJECT_0) {
        void* p = nullptr;
        const D3D12_RANGE all = { 0, (SIZE_T)total };
        if (SUCCEEDED(buf->Map(0, &all, &p)) && p) {
            try { bgr.resize((size_t)w * h * 3); } catch (...) { bgr.clear(); }
            if (!bgr.empty()) {
                const int r = bgra ? 2 : 0, b = bgra ? 0 : 2;
                for (unsigned y = 0; y < h; y++) {
                    const uint8_t* src = (const uint8_t*)p + fp.Offset + (size_t)y * fp.Footprint.RowPitch;
                    uint8_t* dst = bgr.data() + (size_t)y * w * 3;
                    for (unsigned x = 0; x < w; x++, src += 4, dst += 3) { dst[0] = src[b]; dst[1] = src[1]; dst[2] = src[r]; }
                }
                ok = true;
            }
            const D3D12_RANGE none = { 0, 0 };
            buf->Unmap(0, &none);
        }
    }
    if (ev) CloseHandle(ev);
    buf->Release();
    if (fence) fence->Release();

    finish(ok ? bgr.data() : nullptr, w, h, std::filesystem::path(folder), done);
    s.busy.store(false);
}

}  // namespace

bool busy() { return s.busy.load(); }

bool record(ID3D12Device* dev, ID3D12GraphicsCommandList* l, ID3D12Resource* back_buffer, D3D12_RESOURCE_STATES state,
            unsigned part_w, unsigned part_h)
{
    if (!dev || !l || !back_buffer || s.busy.load()) return false;
    D3D12_RESOURCE_DESC bb = back_buffer->GetDesc();
    if (part_w && part_w < bb.Width) bb.Width = part_w;
    if (part_h && part_h < bb.Height) bb.Height = part_h;
    bool bgra;
    switch (bb.Format) {
    case DXGI_FORMAT_R8G8B8A8_UNORM: case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB: case DXGI_FORMAT_R8G8B8A8_TYPELESS: bgra = false; break;
    case DXGI_FORMAT_B8G8R8A8_UNORM: case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
    case DXGI_FORMAT_B8G8R8X8_UNORM: case DXGI_FORMAT_B8G8R8X8_UNORM_SRGB: bgra = true; break;
    default:
        fprintf(stderr, "[shot] the window's picture has a format (%d) the screenshot does not know\n", (int)bb.Format);
        return false;
    }
    if (bb.Dimension != D3D12_RESOURCE_DIMENSION_TEXTURE2D || bb.SampleDesc.Count != 1 || !bb.Width || !bb.Height) return false;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp = {};
    UINT64 total = 0;
    dev->GetCopyableFootprints(&bb, 0, 1, 0, &fp, nullptr, nullptr, &total);
    if (!total || total > (UINT64)1 << 31) return false;
    if (bb.Format == DXGI_FORMAT_R8G8B8A8_TYPELESS) fp.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM;

    if (s.worker.joinable()) s.worker.join();   // the last picture's thread has finished (busy was false)
    D3D12_HEAP_PROPERTIES hp = {};
    hp.Type = D3D12_HEAP_TYPE_READBACK;
    D3D12_RESOURCE_DESC bd = {};
    bd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    bd.Width = total;
    bd.Height = 1;
    bd.DepthOrArraySize = 1;
    bd.MipLevels = 1;
    bd.SampleDesc.Count = 1;
    bd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    ID3D12Resource* buf = nullptr;
    if (FAILED(dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                                            IID_PPV_ARGS(&buf))) || !buf) {
        fprintf(stderr, "[shot] no memory for the picture (%llu bytes)\n", (unsigned long long)total);
        return false;
    }
    buf->SetName(L"gt5-shot-readback");

    trans(l, back_buffer, state, D3D12_RESOURCE_STATE_COPY_SOURCE);
    D3D12_TEXTURE_COPY_LOCATION dst = {};
    dst.pResource = buf;
    dst.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    dst.PlacedFootprint = fp;
    D3D12_TEXTURE_COPY_LOCATION src = {};
    src.pResource = back_buffer;
    src.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    src.SubresourceIndex = 0;
    const D3D12_BOX box = { 0, 0, 0, (UINT)bb.Width, bb.Height, 1 };
    l->CopyTextureRegion(&dst, 0, 0, 0, &src, &box);
    trans(l, back_buffer, D3D12_RESOURCE_STATE_COPY_SOURCE, state);

    s.busy.store(true);
    s.buf = buf;
    s.fp = fp;
    s.total = total;
    s.bgra = bgra;
    return true;
}

void submitted(ID3D12Fence* fence, UINT64 value, const wchar_t* folder, void (*done)(const char* name))
{
    if (!s.buf) return;
    ID3D12Resource* buf = s.buf;
    s.buf = nullptr;
    if (fence) fence->AddRef();
    try {
        s.worker = std::thread(run, buf, s.fp, s.total, s.bgra, fence, value, std::wstring(folder ? folder : L"screenshots"), done);
    } catch (...) {
        buf->Release();
        if (fence) fence->Release();
        s.busy.store(false);
        if (done) done(nullptr);
    }
}

void cancel()
{
    if (!s.buf) return;
    s.buf->Release();
    s.buf = nullptr;
    s.busy.store(false);
}

void shutdown()
{
    if (s.worker.joinable()) s.worker.join();
    cancel();
}

}  // namespace gt5shot
