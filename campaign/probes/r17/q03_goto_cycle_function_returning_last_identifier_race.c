// SPDX-License-Identifier: Apache-2.0
// start creates two writers into one local through a goto cycle and returns the last identifier;
// main joins it: the first writer may still run. 2 race(s) expected.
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
    int round = 0;
    if (count == 0)
        goto create;
    goto test;
create:
    pthread_create(&identifier, NULL, writer, NULL);
test:
    if (round++ < count)
        goto create;
    return identifier;
}

int main(void)
{
    pthread_t identifier = start(1);
    pthread_join(identifier, NULL);
    return shared;
}
