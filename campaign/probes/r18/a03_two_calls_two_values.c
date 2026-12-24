// SPDX-License-Identifier: Apache-2.0
// main calls start(2) or start(1): the first makes two writers.
// Truth: 2 races (main, writer); the first writer is never joined.
#include <pthread.h>
#include <stddef.h>

static int shared;
static pthread_t handle;

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

static void start(int count)
{
    int round = 0;
    if (count == 0)
        goto create;
    goto test;
create:
    pthread_create(&handle, NULL, writer, NULL);
test:
    if (round++ < count)
        goto create;
}

int main(int argc, char** argv)
{
    (void)argv;
    if (argc > 5)
        start(2);
    else
        start(1);
    pthread_join(handle, NULL);
    return shared;
}
