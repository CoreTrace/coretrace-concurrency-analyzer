#include <stdio.h>
static int calls;
static int run(void) { ++calls; return 0; }
int main(int argc, char** argv)
{
    (void)argv;
    signed char n = (signed char)(argc + 127);
    int seen = 0;
    int inner = 0;
    for (int outer = 0; outer < 3; ++outer)
        for (; inner < 1; ++inner)
        {
            seen += run();
            if ((unsigned char)n > 1)
            {
                if (n > 1)
                    continue;
                break;
            }
        }
    printf("v05_sign_then_zero runs=%d expected=3\n", calls);
    return seen;
}
