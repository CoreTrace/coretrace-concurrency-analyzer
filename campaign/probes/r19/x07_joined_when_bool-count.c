#include <stdio.h>
int main(int argc, char** argv)
{
    (void)argv;
    int running = 0;
    _Bool n = argc > 0;
    if (n)
        ++running;
    if (n)
        --running;
    printf("x07_joined_when_bool left=%d expected=0\n", running);
    return 0;
}
