#include <stdio.h>
static int calls;
static void use(void) { ++calls; }
int main(int argc, char **argv)
{
    int inner = 0;
    for (int outer = 0; outer < 3; ++outer)
        for (; inner < 1; ++inner)
        {
            use();
            if (argc > 1)
                break;
        }
    printf("calls=%d\n", calls);
}
