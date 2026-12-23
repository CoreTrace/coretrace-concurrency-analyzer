#include <stdio.h>
static int calls;
static void start(int count)
{
    int round = 0;
    if (count == 0)
        goto create;
    goto test;
create:
    ++calls;
test:
    if (round++ < count)
        goto create;
}

int main(void) { for (int i=0; i<=3; i++) { calls=0; start(i); printf("start(%d) = %d\n", i, calls); } }
