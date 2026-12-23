// SPDX-License-Identifier: Apache-2.0
// Control: main calls start(1) alone: one writer, joined.
// Truth: 0 races, 0 missing joins.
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
    start(1);
    pthread_join(handle, NULL);
    return shared;
}
