/* test_function_table.c - the lifted code's list of functions, for tests that run a finder on an executable without the
 * lifted code (test_extradetail.cpp): filled at run time. A file of its own, as the readers' copy is declared const. */
#include <stdint.h>

struct entry { uint64_t addr; void (*func)(void*); const char* name; };   /* generated/ppu_recomp_table.cpp */
struct entry function_table[600000];
uint64_t function_table_count;

void test_function_table_add(uint64_t addr, void (*func)(void*))
{
    if (function_table_count < sizeof function_table / sizeof function_table[0]) {
        function_table[function_table_count].addr = addr;
        function_table[function_table_count++].func = func;
    }
}
