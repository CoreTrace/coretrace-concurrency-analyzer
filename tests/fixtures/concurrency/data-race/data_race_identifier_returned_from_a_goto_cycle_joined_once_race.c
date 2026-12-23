// SPDX-License-Identifier: Apache-2.0
// start creates writers into one local through a cycle goto builds with two entries, copies each
// identifier in the creation's block and returns the last; main joins it once: the first writer
// may still run (#267).
// Expected: two data races: main's read of shared against the writers' increments, and the
// writers' increments against each other. One missing join, the first writer's.
#include <pthread.h>
#include <stddef.h>

static int shared;

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

static pthread_t start(int count)
{
    pthread_t identifier;
    pthread_t result;
    int round = 0;
    if (count == 0)
        goto again;
create:
    pthread_create(&identifier, NULL, writer, NULL);
    result = identifier;
    if (round++ < count)
        goto again;
    return result;
again:
    goto create;
}

int main(void)
{
    pthread_t identifier = start(1);
    pthread_join(identifier, NULL);
    return shared;
}
