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
            if (n > 1)
            {
                if ((unsigned char)n > 1)
                    continue;
                break;
            }
        }
    printf("n=%d, byte=%u, calls=%d\n", n, (unsigned)(unsigned char)n, calls);
    return seen;
}
