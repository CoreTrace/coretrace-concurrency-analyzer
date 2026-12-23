// SPDX-License-Identifier: Apache-2.0
// main fills slot 0 of a local array once and joins both slots in a loop:
// every writer is joined. 0 race(s) expected.
#include <pthread.h>
#include <stddef.h>

static int shared;

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_t handles[2];
    pthread_create(&handles[0], NULL, writer, NULL);
    for (int index = 0; index < 1; ++index)
        pthread_join(handles[index], NULL);
    return shared;
}
