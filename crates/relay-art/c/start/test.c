// Shapes to begin from, by themselves, for the tools that find memory errors (check.sh). What each does is told in test_made.h.
// run: sizes 5
// run: spun 60
// run: followed
// run: hung
// run: worked 11
#include "start/test_made.h"

int main(int n, char **a) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (test_made(n, a)) return 0;
    printf("test sizes <n> | spun <n> | followed | hung | worked <n>\n");
    return 1;
}
