// SPDX-License-Identifier: Apache-2.0
// start creates one writer and returns its identifier; main calls it twice in a loop
// into one local and joins the local once: the first writer may still run. 2 race(s) expected.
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
    for (int round = 0; round < 2; ++round)
        identifier = start();
    pthread_join(identifier, NULL);
    return shared;
}
