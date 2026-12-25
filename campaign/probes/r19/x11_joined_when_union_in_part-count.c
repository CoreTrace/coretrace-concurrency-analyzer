#include <stdio.h>
int main(int argc, char** argv)
{
    (void)argv;
    int running = 0;
    union { int all; unsigned char low; } n; n.all = argc + 255;
    if (n.all > 1)
        ++running;
    if (n.low > 1)
        --running;
    printf("x11_joined_when_union_in_part left=%d expected=1\n", running);
    return 0;
}
