// SPDX-License-Identifier: Apache-2.0
// start(1) starts a writer into first, which nothing joins, then another into handle through its
// goto cycle, which main joins.
// Expected: two data races, the two writers' writes of shared and main's read of it against the
// first writer's. One missing join, first's.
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

static pthread_t first;

static void start(int count)
{
    int round = 0;
    pthread_create(&first, NULL, writer, NULL);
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
    start(1);
    pthread_join(handle, NULL);
    return shared;
}
