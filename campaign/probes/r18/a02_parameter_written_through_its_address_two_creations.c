// SPDX-License-Identifier: Apache-2.0
// start(1) writes 2 into its parameter through its address: two writers.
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
    int* alias = &count;
    *alias = 2;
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
    start(1);
    pthread_join(handle, NULL);
    return shared;
}
