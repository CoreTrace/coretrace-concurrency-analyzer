// SPDX-License-Identifier: Apache-2.0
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
    start(2);
    pthread_join(handle, NULL);
    return shared;
}
