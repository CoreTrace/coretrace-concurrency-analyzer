// SPDX-License-Identifier: Apache-2.0
// start creates writers into one local once,
// and returns the last identifier, copied in the creation's block; main joins it: nothing else runs.
// 0 race(s) expected.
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
    (void)count;
    pthread_create(&identifier, NULL, writer, NULL);
    result = identifier;
    return result;
}

int main(void)
{
    pthread_t identifier = start(1);
    pthread_join(identifier, NULL);
    return shared;
}
