#include <stdio.h>
int main(int argc, char** argv)
{
    (void)argv;
    int running = 0;
    int n = argc + 256;
    if ((unsigned char)n < 9)
        ++running;
    if ((unsigned char)n < 9)
        --running;
    printf("x05_joined_when_both_narrowed left=%d expected=0\n", running);
    return 0;
}
