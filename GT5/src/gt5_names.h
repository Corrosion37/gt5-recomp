// gt5_names.h -- names of this program's own functions, for the log.
#pragma once
#include <stdint.h>
// The name of the function each address lies in (offsets from where the program was loaded), without what the compiler
// adds to it; "" where there is none. Windows: from gt5.map, which the linker writes beside gt5.exe; Linux: from the
// program itself. Reads one or the other through once (some 20 MB). Returns how many it found. n: up to GT5_NAMES_MOST.
// program, when given: the converted SPU program the function belongs to ("w018CAD00", "j18DE3719"), from its name or, for
// native functions, from its source file's; "" for the port's other functions.
// start, when given: where that function starts.
#define GT5_NAMES_MOST 1024
int gt5_names(const uint64_t* at, int n, char (*out)[64], char (*program)[12], uint64_t* start = 0);
