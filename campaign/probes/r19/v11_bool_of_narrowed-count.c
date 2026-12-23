#include <stdio.h>
static int calls;
static int run(void) { ++calls; return 0; }
int main(int argc, char** argv)
{
    (void)argv;
    int n = argc + 255; _Bool wide = n; _Bool low = (unsigned char)n;
    int seen = 0;
    int inner = 0;
    for (int outer = 0; outer < 3; ++outer)
        for (; inner < 1; ++inner)
        {
            seen += run();
            if (wide)
            {
                if (low)
                    continue;
                break;
            }
        }
    printf("v11_bool_of_narrowed runs=%d expected=3\n", calls);
    return seen;
}
