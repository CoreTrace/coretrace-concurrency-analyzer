// SPDX-License-Identifier: Apache-2.0
// main fills each slot once and joins both slots in a loop:
// every writer is joined. 1 race(s) expected (the two writers overlap).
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
    pthread_create(&handles[0], NULL, writer, NULL);
    pthread_create(&handles[1], NULL, writer, NULL);
    for (int index = 0; index < 2; ++index)
        pthread_join(handles[index], NULL);
    return shared;
}
