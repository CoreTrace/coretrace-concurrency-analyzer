#include <stdio.h>
int main(int argc, char** argv)
{
    (void)argv;
    int running = 0;
    signed char n = (signed char)(argc + 127);
    if ((unsigned char)n > 1)
        ++running;
    if (n > 1)
        --running;
    printf("x03_joined_when_signed left=%d expected=1\n", running);
    return 0;
}
