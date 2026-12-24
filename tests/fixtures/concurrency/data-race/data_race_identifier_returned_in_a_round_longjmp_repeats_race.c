// SPDX-License-Identifier: Apache-2.0
// The loop makes one round, in which longjmp comes back once to the call of start: two writers are
// started, and thread holds the identifier of the second one. The first still runs when main reads
// shared (#267).
// Expected: two data races, the two writers' increments of shared against each other and main's
// read of shared against the first writer's, and one missing join, of the first writer.
#include <pthread.h>
#include <setjmp.h>
#include <stddef.h>

static jmp_buf again;
static volatile int started;
static int shared;

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

static pthread_t start(void)
{
    pthread_t thread;
    pthread_create(&thread, NULL, writer, NULL);
    return thread;
}

int main(void)
{
    pthread_t thread;
    int round = 0;
    do
    {
        setjmp(again);
        thread = start();
        started += 1;
        if (started < 2)
            longjmp(again, 1);
    } while (++round < 1);
    pthread_join(thread, NULL);
    return shared;
}
