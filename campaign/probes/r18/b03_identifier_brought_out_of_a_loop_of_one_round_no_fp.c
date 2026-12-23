// SPDX-License-Identifier: Apache-2.0
// main calls start in a loop of 1 round(s), keeps the last identifier and joins it.
// Truth: 0 races, 0 missing joins.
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
    for (int round = 0; round < 1; ++round)
        identifier = start();
    pthread_join(identifier, NULL);
    return shared;
}
