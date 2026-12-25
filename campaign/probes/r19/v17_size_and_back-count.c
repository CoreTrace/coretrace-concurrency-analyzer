#include <stdio.h>
static int calls;
static int run(void) { ++calls; return 0; }
int main(int argc, char** argv)
{
    (void)argv;
    size_t n = argc + 1;
    int seen = 0;
    int inner = 0;
    for (int outer = 0; outer < 3; ++outer)
        for (; inner < 1; ++inner)
        {
            seen += run();
            if (argc + 0 > 1)
            {
                if ((int)n > 2)
                    continue;
                break;
            }
        }
    printf("v17_size_and_back runs=%d expected=1\n", calls);
    return seen;
}
