// SPDX-License-Identifier: Apache-2.0
// start creates writers into one local through a goto cycle whose creation dominates the return,
// and returns the last identifier, copied in the creation's block; main joins it: the first writer may still run.
// 2 race(s) expected.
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
