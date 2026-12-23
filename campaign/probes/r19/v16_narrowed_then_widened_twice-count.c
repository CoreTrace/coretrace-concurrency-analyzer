#include <stdio.h>
static int calls;
static int run(void) { ++calls; return 0; }
int main(int argc, char** argv)
{
    (void)argv;
    int n = argc + 255;
    int seen = 0;
    int inner = 0;
    for (int outer = 0; outer < 3; ++outer)
        for (; inner < 1; ++inner)
        {
            seen += run();
            if ((int)(unsigned char)n < 9)
            {
                if ((long)(unsigned char)n < 9)
                    continue;
                break;
            }
        }
    printf("v16_narrowed_then_widened_twice runs=%d expected=1\n", calls);
    return seen;
}
