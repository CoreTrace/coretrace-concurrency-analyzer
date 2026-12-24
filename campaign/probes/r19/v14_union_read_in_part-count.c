#include <stdio.h>
static int calls;
static int run(void) { ++calls; return 0; }
int main(int argc, char** argv)
{
    (void)argv;
    union { int all; unsigned char low; } n; n.all = argc + 255;
    int seen = 0;
    int inner = 0;
    for (int outer = 0; outer < 3; ++outer)
        for (; inner < 1; ++inner)
        {
            seen += run();
            if (n.all > 1)
            {
                if (n.low > 1)
                    continue;
                break;
            }
        }
    printf("v14_union_read_in_part runs=%d expected=3\n", calls);
    return seen;
}
