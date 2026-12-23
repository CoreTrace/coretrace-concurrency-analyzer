// SPDX-License-Identifier: Apache-2.0
// start counts to two in a cycle goto builds with two entries, then starts one writer into a global
// handle, which main joins before reading shared.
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
    int i = 0;
    if (count > 1)
        goto bump;
    goto check;
bump:
    ++i;
check:
    if (i < 2)
        goto bump;
    pthread_create(&handle, NULL, writer, NULL);
}

int main(int argc, char** argv)
{
    (void)argv;
    start(argc);
    pthread_join(handle, NULL);
    return shared;
}
