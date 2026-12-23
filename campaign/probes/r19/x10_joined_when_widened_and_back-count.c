#include <stdio.h>
int main(int argc, char** argv)
{
    (void)argv;
    int running = 0;
    int n = argc + 255;
    if (n > 1)
        ++running;
    if ((int)(long)n > 1)
        --running;
    printf("x10_joined_when_widened_and_back left=%d expected=0\n", running);
    return 0;
}
