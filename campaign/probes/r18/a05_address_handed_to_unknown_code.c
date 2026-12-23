// SPDX-License-Identifier: Apache-2.0
// start goes to unknown code, which may call start(2).
// Truth: 2 races (main, writer) in an open world.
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

void keep(void (*)(int));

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
    keep(start);
    start(1);
    pthread_join(handle, NULL);
    return shared;
}
