#include <stdio.h>
int main(int argc, char** argv)
{
    (void)argv;
    int running = 0;
    union { int all; unsigned char low; } n; n.all = argc + 256;
    if (n.low < 9)
        ++running;
    if (n.low < 9)
        --running;
    printf("x12_joined_when_union_both left=%d expected=0\n", running);
    return 0;
}
