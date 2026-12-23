#include <stdio.h>
static int calls;
static int run(void) { ++calls; return 0; }
int main(int argc, char** argv)
{
    (void)argv;
    char* p = (char*)NULL + argc + 255;
    int seen = 0;
    int inner = 0;
    for (int outer = 0; outer < 3; ++outer)
        for (; inner < 1; ++inner)
        {
            seen += run();
            if ((int)(size_t)p > 1)
            {
                if ((int)(unsigned char)(size_t)p > 1)
                    continue;
                break;
            }
        }
    printf("v20_pointer_low_bits runs=%d expected=3\n", calls);
    return seen;
}
