/* test_onegame.c -- the "game" of test_onegame.sh: src/gt5_onegame.c is linked in as it is and runs before this. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
int main(void)
{
    fprintf(stderr, "the game runs\n");
    fflush(stderr);
    sleep(getenv("ONETEST_S") ? (unsigned)atoi(getenv("ONETEST_S")) : 60);
    return 0;
}
