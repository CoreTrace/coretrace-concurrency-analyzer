// SPDX-License-Identifier: Apache-2.0
// start creates one writer and returns its identifier; main calls it twice through a cycle goto
// builds with two entries, which no loop stands for, keeps each identifier in one local and joins
// the local once: the first writer may still run (#267).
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

static pthread_t start(void)
{
    pthread_t identifier;
    pthread_create(&identifier, NULL, writer, NULL);
    return identifier;
}

int main(void)
{
    pthread_t identifier;
    int round = 0;
    if (shared == 0)
        goto call;
    goto test;
call:
    identifier = start();
test:
    if (round++ < 1)
        goto call;
    pthread_join(identifier, NULL);
    return shared;
}
