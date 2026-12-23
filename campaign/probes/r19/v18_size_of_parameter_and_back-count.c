#include <stdio.h>
static int calls;
static int run(void) { ++calls; return 0; }
int main(int argc, char** argv)
{
    (void)argv;
    size_t n = argc;
    int seen = 0;
    int inner = 0;
    for (int outer = 0; outer < 3; ++outer)
        for (; inner < 1; ++inner)
        {
            seen += run();
            if (argc < 9)
            {
                if ((int)n < 9)
                    continue;
                break;
            }
        }
    printf("v18_size_of_parameter_and_back runs=%d expected=1\n", calls);
    return seen;
}
