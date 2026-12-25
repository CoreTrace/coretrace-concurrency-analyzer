#include <stdio.h>
static int calls;
static int run(void) { ++calls; return 0; }
int main(int argc, char** argv)
{
    (void)argv;
    int seen = 0;
    int inner = 0;
    for (int outer = 0; outer < 3; ++outer)
        for (; inner < 1; ++inner)
        {
            seen += run();
            if (argc > 1)
            {
                if ((unsigned char)argc > 1)
                    continue;
                break;
            }
        }
    printf("v12_parameter_itself runs=%d expected=3\n", calls);
    return seen;
}
