// Shapes to begin from, by themselves, for the tools that find memory errors (check.sh). What each does is told in test_live.h (what lives) and test_made.h (what is made).
// run: sizes 5
// run: spun 60
// run: followed
// run: hung
// run: worked 11
// run: laid 4
// run: larger
// run: skin 2 9 10 3
// run: skin 2 3 4 4
// run: skin 2 25 26 3
// run: looked 2 24 26
// run: set 2 2
// threads: skin 4 25 26 4
#include "start/test_live.h"
#include "start/test_made.h"

int main(int n, char **a) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (test_live(n, a)) return bad != 0;
    if (test_made(n, a)) return 0;
    printf("test laid <n> | larger | skin <threads> <from> <to> <by> | set <threads> <n> | sizes <n> | spun <n> | followed | hung | worked <n>\n");
    return 1;
}
