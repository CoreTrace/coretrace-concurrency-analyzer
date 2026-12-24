#include <stdio.h>
int main(int argc, char** argv)
{
    (void)argv;
    int running = 0;
    int n = argc + 255;
    if (n > 1)
        ++running;
    if (*(unsigned char*)&n > 1)
        --running;
    printf("x04_joined_when_read_in_part left=%d expected=1\n", running);
    return 0;
}
