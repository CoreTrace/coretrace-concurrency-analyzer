#include <stdio.h>
static int calls;
static int run(void) { ++calls; return 0; }
int main(int argc, char** argv)
{
    (void)argv;
    _Bool n = argc > 0;
    int seen = 0;
    int inner = 0;
    for (int outer = 0; outer < 3; ++outer)
        for (; inner < 1; ++inner)
        {
            seen += run();
            if (n)
            {
                if (n)
                    continue;
                break;
            }
        }
    printf("v10_bool_kept runs=%d expected=1\n", calls);
    return seen;
}
