#include <stdio.h>
int main(int argc, char** argv)
{
    (void)argv;
    int running = 0;
    char n = (char)(argc + 1);
    if (n > 1)
        ++running;
    if (n > 1)
        --running;
    printf("x08_joined_when_char left=%d expected=0\n", running);
    return 0;
}
