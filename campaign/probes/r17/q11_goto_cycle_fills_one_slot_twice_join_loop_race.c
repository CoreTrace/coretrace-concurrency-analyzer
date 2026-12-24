// SPDX-License-Identifier: Apache-2.0
// main fills slot 0 twice through a goto cycle, slot 1 once, and joins both slots in a loop:
// the first writer started into slot 0 may still run. 2 race(s) expected.
#include <pthread.h>
#include <stddef.h>

static int shared;
static pthread_t handles[2];

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

int main(void)
{
    int round = 0;
    if (shared == 0)
        goto create;
    goto test;
create:
    pthread_create(&handles[0], NULL, writer, NULL);
test:
    if (round++ < 1)
        goto create;
    pthread_create(&handles[1], NULL, writer, NULL);
    for (int index = 0; index < 2; ++index)
        pthread_join(handles[index], NULL);
    return shared;
}
