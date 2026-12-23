// SPDX-License-Identifier: Apache-2.0
// start(0) enters its goto cycle at the creation, and its test never stays: one writer is started
// into the handle, and main joins it before reading shared.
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

int main(void)
{
    start(0);
    pthread_join(handle, NULL);
    return shared;
}
