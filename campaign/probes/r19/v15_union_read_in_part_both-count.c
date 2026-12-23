#include <stdio.h>
static int calls;
static int run(void) { ++calls; return 0; }
int main(int argc, char** argv)
{
    (void)argv;
    union { int all; unsigned char low; } n; n.all = argc + 256;
    int seen = 0;
    int inner = 0;
    for (int outer = 0; outer < 3; ++outer)
        for (; inner < 1; ++inner)
        {
            seen += run();
            if (n.low < 9)
            {
                if (n.low < 9)
                    continue;
                break;
            }
        }
    printf("v15_union_read_in_part_both runs=%d expected=1\n", calls);
    return seen;
}
