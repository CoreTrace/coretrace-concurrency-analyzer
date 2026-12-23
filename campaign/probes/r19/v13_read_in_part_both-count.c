#include <stdio.h>
static int calls;
static int run(void) { ++calls; return 0; }
int main(int argc, char** argv)
{
    (void)argv;
    int n = argc + 256;
    int seen = 0;
    int inner = 0;
    for (int outer = 0; outer < 3; ++outer)
        for (; inner < 1; ++inner)
        {
            seen += run();
            if (*(unsigned char*)&n < 9)
            {
                if (*(unsigned char*)&n < 9)
                    continue;
                break;
            }
        }
    printf("v13_read_in_part_both runs=%d expected=1\n", calls);
    return seen;
}
