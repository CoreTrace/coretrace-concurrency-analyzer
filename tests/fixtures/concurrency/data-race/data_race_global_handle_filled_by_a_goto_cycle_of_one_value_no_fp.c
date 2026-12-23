// SPDX-License-Identifier: Apache-2.0
// main, which takes parameters, calls start from one place and hands it one value: its goto cycle
// starts one writer into the handle, and main joins it before reading shared.
// Expected: no data race and no missing join.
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
    (void)argc;
    (void)argv;
    start(1);
    pthread_join(handle, NULL);
    return shared;
}
