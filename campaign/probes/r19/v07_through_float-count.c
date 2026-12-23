#include <stdio.h>
static int calls;
static int run(void) { ++calls; return 0; }
int main(int argc, char** argv)
{
    (void)argv;
    double n = argc + 0.9999999999;
    int seen = 0;
    int inner = 0;
    for (int outer = 0; outer < 3; ++outer)
        for (; inner < 1; ++inner)
        {
            seen += run();
            if ((int)(float)n > 1)
            {
                if ((int)n > 1)
                    continue;
                break;
            }
        }
    printf("v07_through_float runs=%d expected=3\n", calls);
    return seen;
}
