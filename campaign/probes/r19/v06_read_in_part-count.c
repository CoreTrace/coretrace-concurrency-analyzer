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
                if (*(unsigned char*)&n > 1)
                    continue;
                break;
            }
        }
    printf("v06_read_in_part runs=%d expected=3\n", calls);
    return seen;
}
