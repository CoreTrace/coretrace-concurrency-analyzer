// SPDX-License-Identifier: Apache-2.0
// start counts to two in a cycle goto builds with two entries, then starts one writer and returns
// its identifier, which main joins before reading shared.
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

static pthread_t start(int count)
{
    int i = 0;
    if (count > 1)
        goto bump;
    goto check;
bump:
    ++i;
check:
    if (i < 2)
        goto bump;
    pthread_t identifier;
    pthread_create(&identifier, NULL, writer, NULL);
    pthread_t result = identifier;
    return result;
}

int main(int argc, char** argv)
{
    (void)argv;
    pthread_t identifier;
    identifier = start(argc);
    pthread_join(identifier, NULL);
    return shared;
}
