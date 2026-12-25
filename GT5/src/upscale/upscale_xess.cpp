// upscale_xess.cpp - gt5_upscale_xess.dll: Intel XeSS Super Resolution behind gt5_upscale.h: anti-aliasing at the
// picture's own size, or the picture drawn smaller and rebuilt. Direct3D 12, any graphics card with shader model 6.4
// (Intel's own version on an Arc, the general one on every other card). No frame generation: Intel's wants the swap
// chain, which this renderer keeps to itself.
//
// This file is the project's own; what it includes (xess\xess.h, xess\xess_d3d12.h) and loads at run time
// (libxess.dll, signed by Intel) is Intel's XeSS SDK, which is NOT part of the project: scripts\add_xess.ps1 fetches it
// from Intel's repository on the player's PC, when the player picks XeSS, and builds this DLL there. libxess.dll sits
// next to it. The game loads gt5_upscale_xess.dll if it is there and never needs it. Nothing of Intel's is linked: the
// functions are taken from libxess.dll by name.
//
// What the renderer hands over is what XeSS asks for: vectors this frame -> the one before in pixels of the render size
// without the jitter, a float depth 0 near .. 1 far, the jitter in render pixels with the sign FSR has too, the inputs in
// NON_PIXEL_SHADER_RESOURCE and the output in UNORDERED_ACCESS. The picture is 8 bits a channel, display-referred
// (XESS_INIT_FLAG_LDR_INPUT_COLOR, exposure 1, as Intel's guide has it for such a picture).
//
// GT5_XESS_DIR=<folder>: libxess.dll from there (tests). GT5_XESS_DEBUG=1: Intel's messages of every kind in the log.
//
// One thread (the renderer's): XeSS is not thread safe.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <d3d12.h>
#include <wintrust.h>
#include <softpub.h>
#include <wincrypt.h>

#include "xess/xess_d3d12.h"

#include "gt5_upscale.h"

namespace {

decltype(&xessGetVersion) fVersion;
decltype(&xessGetIntelXeFXVersion) fIntelVersion;
decltype(&xessGetOptimalInputResolution) fOptimal;
decltype(&xessSetVelocityScale) fVelocityScale;
decltype(&xessSetLoggingCallback) fLogging;
decltype(&xessIsOptimalDriver) fDriver;
decltype(&xessDestroyContext) fDestroy;
decltype(&xessD3D12CreateContext) fCreate;
decltype(&xessD3D12Init) fInit;
decltype(&xessD3D12Execute) fExecute;

HMODULE s_lib;
ID3D12Device* s_device;
bool s_started, s_ok;          // xess_start ran (once: Intel's DLL stays loaded), and it can be used
char s_why[200], s_error[240], s_version[48];
int s_result;                  // of the first context, for the log
bool s_debug;

xess_context_handle_t s_ctx;
bool s_made;                   // xessD3D12Init has run in s_ctx
unsigned s_rw, s_rh, s_ow, s_oh;
float s_mv_x, s_mv_y;          // the vectors' scale the context has

const char* rc_name(xess_result_t r)
{
    switch (r) {
    case XESS_RESULT_WARNING_NONEXISTING_FOLDER: return "no folder for its dump";
    case XESS_RESULT_WARNING_OLD_DRIVER: return "an old graphics driver";
    case XESS_RESULT_SUCCESS: return "ok";
    case XESS_RESULT_ERROR_UNSUPPORTED_DEVICE: return "this graphics card can't run it";
    case XESS_RESULT_ERROR_UNSUPPORTED_DRIVER: return "the graphics driver is too old";
    case XESS_RESULT_ERROR_UNINITIALIZED: return "not set up";
    case XESS_RESULT_ERROR_INVALID_ARGUMENT: return "invalid argument";
    case XESS_RESULT_ERROR_DEVICE_OUT_OF_MEMORY: return "out of video memory";
    case XESS_RESULT_ERROR_DEVICE: return "Direct3D returned an error";
    case XESS_RESULT_ERROR_NOT_IMPLEMENTED: return "not implemented";
    case XESS_RESULT_ERROR_INVALID_CONTEXT: return "invalid context";
    case XESS_RESULT_ERROR_OPERATION_IN_PROGRESS: return "still at work";
    case XESS_RESULT_ERROR_UNSUPPORTED: return "not supported as it is set up";
    case XESS_RESULT_ERROR_CANT_LOAD_LIBRARY: return "a library couldn't be loaded";
    case XESS_RESULT_ERROR_WRONG_CALL_ORDER: return "called in the wrong order";
    default: return "unknown";
    }
}
void set_error(const char* what, xess_result_t r) { snprintf(s_error, sizeof s_error, "%s: %s (%d)", what, rc_name(r), (int)r); }

void xess_message(const char* message, xess_logging_level_t level)
{
    fprintf(stderr, "[xess] %s: %s\n", level == XESS_LOGGING_LEVEL_ERROR ? "error" : level == XESS_LOGGING_LEVEL_WARNING ? "warning" : "note", message ? message : "");
}

// Intel's DLL must be Intel's: Authenticode valid and the signer's name Intel's.
bool signed_by_intel(const wchar_t* path)
{
    WINTRUST_FILE_INFO fi = {};
    fi.cbStruct = sizeof fi; fi.pcwszFilePath = path;
    WINTRUST_DATA wd = {};
    wd.cbStruct = sizeof wd; wd.dwUIChoice = WTD_UI_NONE; wd.fdwRevocationChecks = WTD_REVOKE_NONE;
    wd.dwUnionChoice = WTD_CHOICE_FILE; wd.pFile = &fi; wd.dwStateAction = WTD_STATEACTION_VERIFY;
    wd.dwProvFlags = WTD_CACHE_ONLY_URL_RETRIEVAL;
    GUID pol = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    bool ok = false;
    if (WinVerifyTrust(nullptr, &pol, &wd) == ERROR_SUCCESS) {
        CRYPT_PROVIDER_DATA* pd = WTHelperProvDataFromStateData(wd.hWVTStateData);
        CRYPT_PROVIDER_SGNR* sg = pd ? WTHelperGetProvSignerFromChain(pd, 0, FALSE, 0) : nullptr;
        CRYPT_PROVIDER_CERT* c = sg ? WTHelperGetProvCertFromChain(sg, 0) : nullptr;
        wchar_t name[256] = L"";
        if (c && c->pCert) CertGetNameStringW(c->pCert, CERT_NAME_SIMPLE_DISPLAY_TYPE, 0, nullptr, name, 256);
        ok = wcsstr(name, L"Intel Corporation") != nullptr;
    }
    wd.dwStateAction = WTD_STATEACTION_CLOSE;
    WinVerifyTrust(nullptr, &pol, &wd);
    return ok;
}

// libxess.dll: beside this DLL, or in GT5_XESS_DIR (tests).
bool find_lib(wchar_t* out)
{
    wchar_t dir[MAX_PATH] = L"";
    const DWORD e = GetEnvironmentVariableW(L"GT5_XESS_DIR", dir, MAX_PATH);
    if (!e || e >= MAX_PATH) {
        HMODULE self = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                (LPCWSTR)(void*)&find_lib, &self) || !self) return false;
        const DWORD n = GetModuleFileNameW(self, dir, MAX_PATH);
        wchar_t* cut = n && n < MAX_PATH ? wcsrchr(dir, L'\\') : nullptr;
        if (!cut) return false;
        *cut = 0;
    }
    _snwprintf(out, MAX_PATH + 16, L"%ls\\libxess.dll", dir);
    out[MAX_PATH + 15] = 0;
    return GetFileAttributesW(out) != INVALID_FILE_ATTRIBUTES;
}

template <class F> bool take(F& f, const char* name) { f = (F)(void*)GetProcAddress(s_lib, name); return f != nullptr; }

bool new_context()
{
    s_ctx = nullptr;
    const xess_result_t rc = fCreate(s_device, &s_ctx);
    if (rc < 0 || !s_ctx) { s_ctx = nullptr; set_error("Intel XeSS can't start here", rc); s_result = (int)rc; return false; }
    fLogging(s_ctx, s_debug ? XESS_LOGGING_LEVEL_DEBUG : XESS_LOGGING_LEVEL_ERROR, xess_message);
    return true;
}

void xess_start(ID3D12Device* device)
{
    if (s_started) return;
    s_started = true;
    s_device = device;
    const char* d = getenv("GT5_XESS_DEBUG");
    s_debug = d && *d && *d != '0';
    wchar_t path[MAX_PATH + 16];
    if (!find_lib(path)) { snprintf(s_why, sizeof s_why, "Intel's libxess.dll is missing: choose Intel XeSS in the launcher's settings again"); return; }
    if (!signed_by_intel(path)) { snprintf(s_why, sizeof s_why, "libxess.dll next to the game isn't signed by Intel"); return; }
    s_lib = LoadLibraryExW(path, nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!s_lib) { snprintf(s_why, sizeof s_why, "Intel's libxess.dll could not be loaded (Windows error %lu)", GetLastError()); return; }
    if (!take(fVersion, "xessGetVersion") || !take(fIntelVersion, "xessGetIntelXeFXVersion") || !take(fOptimal, "xessGetOptimalInputResolution") ||
        !take(fVelocityScale, "xessSetVelocityScale") || !take(fLogging, "xessSetLoggingCallback") || !take(fDriver, "xessIsOptimalDriver") ||
        !take(fDestroy, "xessDestroyContext") || !take(fCreate, "xessD3D12CreateContext") || !take(fInit, "xessD3D12Init") ||
        !take(fExecute, "xessD3D12Execute")) {
        snprintf(s_why, sizeof s_why, "Intel's libxess.dll is another version than this plug-in was made for");
        return;
    }
    xess_version_t v = {};
    if (fVersion(&v) == XESS_RESULT_SUCCESS) snprintf(s_version, sizeof s_version, "%u.%u.%u", v.major, v.minor, v.patch);
    if (!new_context()) { snprintf(s_why, sizeof s_why, "%.190s", s_error); return; }
    xess_version_t own = {};
    if (fIntelVersion(s_ctx, &own) == XESS_RESULT_SUCCESS && (own.major || own.minor || own.patch))
        fprintf(stderr, "[xess] %s, Intel's own version %u.%u.%u for this graphics card\n", s_version, own.major, own.minor, own.patch);
    else
        fprintf(stderr, "[xess] %s, the version for every graphics card\n", s_version);
    if (fDriver(s_ctx) == XESS_RESULT_WARNING_OLD_DRIVER) fprintf(stderr, "[xess] Intel says that a newer graphics driver would suit it better\n");
    s_ok = true;
}

int xe_init(ID3D12Device* device, const wchar_t* dir, gt5_upscale_caps* caps)
{
    (void)dir;
    xess_start(device);
    memset(caps, 0, sizeof *caps);
    snprintf(caps->name, sizeof caps->name, "Intel XeSS");
    caps->available = s_ok;
    caps->needs_driver = s_result == XESS_RESULT_ERROR_UNSUPPORTED_DRIVER;
    caps->init_result = s_result;
    snprintf(caps->message, sizeof caps->message, "%s", s_why);
    return 1;
}

xess_quality_settings_t quality_of(gt5_upscale_mode m)
{
    switch (m) {
    case GT5_UPSCALE_QUALITY:           return XESS_QUALITY_SETTING_QUALITY;
    case GT5_UPSCALE_BALANCED:          return XESS_QUALITY_SETTING_BALANCED;
    case GT5_UPSCALE_PERFORMANCE:       return XESS_QUALITY_SETTING_PERFORMANCE;
    case GT5_UPSCALE_ULTRA_PERFORMANCE: return XESS_QUALITY_SETTING_ULTRA_PERFORMANCE;
    default:                            return XESS_QUALITY_SETTING_AA;
    }
}

// The render size, by Intel's own word (1.7, 2.0, 2.3 and 3.0 times smaller each way for the four modes now).
int xe_optimal(unsigned out_w, unsigned out_h, gt5_upscale_mode mode, unsigned* render_w, unsigned* render_h)
{
    if (!s_ok || !out_w || !out_h || !render_w || !render_h) return 0;
    if (!s_ctx && !new_context()) return 0;
    const xess_2d_t out = { out_w, out_h };
    xess_2d_t best = {}, least = {}, most = {};
    const xess_result_t rc = fOptimal(s_ctx, &out, quality_of(mode), &best, &least, &most);
    if (rc < 0 || !best.x || !best.y || best.x > out_w || best.y > out_h) { set_error("Intel XeSS has no size for this output", rc); return 0; }
    *render_w = best.x; *render_h = best.y;
    return 1;
}

void xe_destroy()
{
    if (s_ctx && fDestroy) fDestroy(s_ctx);
    s_ctx = nullptr;
    s_made = false;
    s_rw = s_rh = s_ow = s_oh = 0;
}

int xe_create(ID3D12GraphicsCommandList* list, unsigned render_w, unsigned render_h, unsigned out_w, unsigned out_h,
              gt5_upscale_mode mode, unsigned flags, int preset)
{
    (void)list; (void)preset;                      // it uploads on a queue of its own; it has no model variants
    if (!s_ok) { snprintf(s_error, sizeof s_error, "%s", s_why[0] ? s_why : "Intel XeSS is not available"); return 0; }
    if (!render_w || !render_h || !out_w || !out_h || render_w > out_w || render_h > out_h) {
        snprintf(s_error, sizeof s_error, "Intel XeSS was asked for %ux%u to %ux%u", render_w, render_h, out_w, out_h);
        return 0;
    }
    if (s_made) xe_destroy();                      // every list that used it has finished (gt5_upscale.h)
    if (!s_ctx && !new_context()) return 0;
    xess_d3d12_init_params_t p = {};
    p.outputResolution = { out_w, out_h };
    p.qualitySetting = quality_of(mode);
    p.initFlags = flags & GT5_UPSCALE_HDR ? (flags & GT5_UPSCALE_AUTO_EXPOSURE ? XESS_INIT_FLAG_ENABLE_AUTOEXPOSURE : 0) : XESS_INIT_FLAG_LDR_INPUT_COLOR;
    if (flags & GT5_UPSCALE_MV_OUTPUT_SIZE) p.initFlags |= XESS_INIT_FLAG_HIGH_RES_MV;
    if (flags & GT5_UPSCALE_MV_JITTERED) p.initFlags |= XESS_INIT_FLAG_JITTERED_MV;
    if (flags & GT5_UPSCALE_DEPTH_INVERTED) p.initFlags |= XESS_INIT_FLAG_INVERTED_DEPTH;
    p.creationNodeMask = p.visibleNodeMask = 1;
    const xess_result_t rc = fInit(s_ctx, &p);
    if (rc < 0) { set_error("Intel XeSS could not be made for these sizes", rc); xe_destroy(); return 0; }
    s_made = true;
    s_mv_x = s_mv_y = 1.0f;
    s_rw = render_w; s_rh = render_h; s_ow = out_w; s_oh = out_h;
    fprintf(stderr, "[xess] %s made: %ux%u to %ux%u\n", s_version, render_w, render_h, out_w, out_h);
    return 1;
}

float half(float v) { return v < -0.5f ? -0.5f : v > 0.5f ? 0.5f : v; }   // the range it takes

int xe_evaluate(const gt5_upscale_frame* fr)
{
    if (!s_made) { snprintf(s_error, sizeof s_error, "Intel XeSS was not made"); return 0; }
    if (!fr || !fr->list || !fr->color || !fr->depth || !fr->motion || !fr->output) {
        snprintf(s_error, sizeof s_error, "Intel XeSS was given a frame without a list, a picture, depth, vectors or an output texture");
        return 0;
    }
    const unsigned rw = fr->render_w ? fr->render_w : s_rw, rh = fr->render_h ? fr->render_h : s_rh;
    if (rw > s_rw || rh > s_rh) {
        snprintf(s_error, sizeof s_error, "Intel XeSS was made for up to %ux%u and is given %ux%u", s_rw, s_rh, rw, rh);
        return 0;
    }
    const float mx = fr->mv_scale_x == 0.0f ? 1.0f : fr->mv_scale_x, my = fr->mv_scale_y == 0.0f ? 1.0f : fr->mv_scale_y;
    if (mx != s_mv_x || my != s_mv_y) {
        const xess_result_t rc = fVelocityScale(s_ctx, mx, my);
        if (rc < 0) { set_error("Intel XeSS and the vectors' scale", rc); return 0; }
        s_mv_x = mx; s_mv_y = my;
    }
    xess_d3d12_execute_params_t p = {};
    p.pColorTexture = fr->color;
    p.pVelocityTexture = fr->motion;
    p.pDepthTexture = fr->depth;
    p.pOutputTexture = fr->output;
    p.jitterOffsetX = half(fr->jitter_x); p.jitterOffsetY = half(fr->jitter_y);
    p.exposureScale = 1.0f;
    p.resetHistory = fr->reset != 0;
    p.inputWidth = rw; p.inputHeight = rh;
    const xess_result_t rc = fExecute(s_ctx, fr->list, &p);
    if (rc < 0) { set_error("Intel XeSS", rc); return 0; }
    return 1;
}

void xe_shutdown(ID3D12Device* device)
{
    (void)device;
    xe_destroy();
    // Intel's DLL stays loaded, as the other makers' do: unloading it under a device that still lives is not worth the risk.
    s_ok = false;
    s_device = nullptr;
}

const char* xe_last_error() { return s_error; }

const gt5_upscale_api kApi = {
    GT5_UPSCALE_API_VERSION, xe_init, xe_optimal, xe_create, xe_evaluate, xe_destroy, xe_shutdown, xe_last_error,
    nullptr, nullptr, nullptr, nullptr, nullptr,   // no frame generator
};

}  // namespace

extern "C" __declspec(dllexport) const gt5_upscale_api* gt5_upscale_get(void) { return &kApi; }
// The version in use, for the line under Upscaling (gt5_upscale.h, GT5_UPSCALE_IN_USE_NAME); "" while none is made.
extern "C" __declspec(dllexport) const char* gt5_upscale_in_use(void) { return s_made ? s_version : ""; }
