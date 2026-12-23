#include <stdio.h>
int main(int argc, char** argv)
{
    (void)argv;
    int running = 0;
    double n = argc + 0.9999999999;
    if ((int)(float)n > 1)
        ++running;
    if ((int)n > 1)
        --running;
    printf("x06_joined_when_float left=%d expected=1\n", running);
    return 0;
}
