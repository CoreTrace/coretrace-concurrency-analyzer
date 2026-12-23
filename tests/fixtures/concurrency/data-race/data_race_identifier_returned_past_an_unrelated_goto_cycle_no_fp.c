// SPDX-License-Identifier: Apache-2.0
// start returns the identifier of the writer it starts, and main joins it before reading shared.
// Before the call, a cycle goto builds with two entries counts to two: it repeats no call.
// Expected: no data race and no missing join.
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

int main(int argc, char** argv)
{
    (void)argv;
    int i = 0;
    if (argc > 1)
        goto bump;
    goto check;
bump:
    ++i;
check:
    if (i < 2)
        goto bump;
    pthread_t identifier;
    identifier = start();
    pthread_join(identifier, NULL);
    return shared;
}
