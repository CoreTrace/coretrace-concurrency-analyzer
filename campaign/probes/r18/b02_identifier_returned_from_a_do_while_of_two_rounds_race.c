// SPDX-License-Identifier: Apache-2.0
// start creates writers in a do-while running 2 round(s), returns the last identifier; main joins it.
// Truth: 2 races (main, writer); the first writer is never joined.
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
    int round = 0;
    do
        pthread_create(&identifier, NULL, writer, NULL);
    while (round++ < 1);
    return identifier;
}

int main(void)
{
    pthread_t identifier = start();
    pthread_join(identifier, NULL);
    return shared;
}
