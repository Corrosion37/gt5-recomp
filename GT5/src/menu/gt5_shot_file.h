// gt5_shot_file.h - [shot] a screenshot's file: its name, the PNG, the framed copy and the word in the corner. Used by both
// renderers' screenshots (gt5_shot_dx12.cpp, gt5_shot_vk.cpp), on their own threads. Windows' own picture codecs write the
// PNG there, stb_image_write (runtime/libs/codec) elsewhere.
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>

namespace gt5shot {

std::string utf8(const std::filesystem::path& p);

// The picture is there (rows of blue, green, red bytes) or could not be had (bgr NULL): writes <folder>/GT5_<date>_<time>.png
// (nothing is overwritten), a framed copy beside it when one is asked for, says so in the log, and calls done with the file's
// name (UTF-8), or with NULL when it could not be written.
void finish(const uint8_t* bgr, unsigned w, unsigned h, const std::filesystem::path& folder, void (*done)(const char* name));

}  // namespace gt5shot
