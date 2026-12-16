// SPDX-License-Identifier: Apache-2.0
// The helper starts the worker twice in a loop, copies each identifier right after its creation
// from a local only it names, and returns the last copy: the value names the last worker alone, and
// the first is never joined (#241). Expected: the two workers race on shared, main's read of shared
// races with them, and the first worker is not joined.
#include <pthread.h>
#include <stddef.h>
static int shared;
static void* worker(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}
static pthread_t start_workers(void)
{
    pthread_t saved;
    for (int round = 0; round < 2; ++round)
    {
        pthread_t thread;
        pthread_create(&thread, NULL, worker, NULL);
        saved = thread;
    }
    return saved;
}
int main(void)
{
    pthread_t last = start_workers();
    pthread_join(last, NULL);
    return shared;
}
