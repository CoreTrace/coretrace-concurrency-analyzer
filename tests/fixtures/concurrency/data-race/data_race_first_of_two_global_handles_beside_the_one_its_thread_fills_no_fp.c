// SPDX-License-Identifier: Apache-2.0
// The writer starts idle into the second of two handles and joins it. The first, at the address of
// the array, stays the writer's, and main's join ends it before main reads shared (#249, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static int shared;
static pthread_t threads[2];

static void* writer(void* argument)
{
    (void)argument;
    pthread_create(&threads[1], NULL, idle, NULL);
    pthread_join(threads[1], NULL);
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&threads[0], NULL, writer, NULL);
    pthread_join(threads[0], NULL);
    return shared;
}
