// gt5_photo_file.h - [photo] writing pictures: Photo Mode's photo as a 16-bit PNG, and [plook] a framed copy of
// any picture (a crop to another shape, a border, a caption), always as a file of its own beside the
// original, which is never changed. Used by gt5_photo.cpp (the photo, and the screenshot key's framed copy).
// Nothing here knows the menu or the GPU, so a small test program can write pictures with it.
#pragma once
#include <windows.h>
#include <stdint.h>
#include <filesystem>
#include <string>

namespace gt5photofile {

enum Crop { CROP_NONE = 0, CROP_4_5, CROP_1_1, CROP_3_2, CROP_16_9, CROP_21_9, CROP_9_16 };
enum Border { BORDER_NONE = 0, BORDER_WHITE, BORDER_BLACK, BORDER_GALLERY };

struct Look {
    int crop = CROP_NONE;
    int border = BORDER_NONE;
    bool caption_date = false;   // the date and time the picture was taken
    std::wstring caption;        // the player's own text (UTF-16); {date} in it becomes the date
    bool any() const { return crop != CROP_NONE || border != BORDER_NONE || caption_date || !caption.empty(); }
};

// GT5_PHOTO_CROP ("", 4:5, 1:1, 3:2, 16:9, 21:9, 9:16), GT5_PHOTO_BORDER ("", white, black, gallery) and
// GT5_PHOTO_CAPTION ("" none, "date": the date and time the picture was taken, anything else: that text (UTF-8),
// with {date} in it replaced by the date) as a look. True: something is chosen, so a framed copy is written.
bool look_from_settings(const char* crop, const char* border, const char* caption, Look* out);

// The part of a w x h picture a crop keeps: the largest rectangle of that shape, in the middle.
void crop_rect(int crop, unsigned w, unsigned h, unsigned* x, unsigned* y, unsigned* cw, unsigned* ch);

// The caption's text for a picture taken at `when` ("" when there is none).
std::wstring caption_text(const Look& look, const SYSTEMTIME& when);

// <folder>\GT5_<date>_<time><suffix>.png for `when` that doesn't exist yet (then _2, _3 ...): nothing is
// overwritten. The folder is made if needed.
bool free_name(const std::filesystem::path& folder, const SYSTEMTIME& when, const wchar_t* suffix, std::filesystem::path* out);

// PNG files through Windows' own picture codecs (WIC). bgr: rows of blue, green, red bytes. rgb16: rows of red,
// green, blue 16-bit values (0..65535, the screen's curve). A file that can't be written whole is removed.
bool write_png8(const std::filesystem::path& file, const uint8_t* bgr, unsigned w, unsigned h);
bool write_png16(const std::filesystem::path& file, const uint16_t* rgb16, unsigned w, unsigned h);

// The framed copy of a picture (rows of blue, green, red bytes): <original's name>_framed.png beside it, never
// over an existing file. `when`: the time the picture was taken. True: written, its path in *out.
bool write_framed(const std::filesystem::path& original, const Look& look, const uint8_t* bgr, unsigned w, unsigned h,
                  const SYSTEMTIME& when, std::filesystem::path* out);

// The framed picture itself, in memory (what write_framed writes): *ow x *oh rows of blue, green, red bytes.
bool frame(const Look& look, const uint8_t* bgr, unsigned w, unsigned h, const SYSTEMTIME& when, std::string* out,
           unsigned* ow, unsigned* oh);

std::string utf8(const std::wstring& w);

}  // namespace gt5photofile
