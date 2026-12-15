// SPDX-License-Identifier: Apache-2.0
// The helper starts the thread twice in a loop and returns the last identifier: the value names the
// last thread alone. Expected: the two threads race on shared, main's read of shared races with
// them, and the first thread is not joined.
#include <pthread.h>
#include <stddef.h>
static int shared;
static void* worker(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}
static pthread_t start_worker(void)
{
    pthread_t thread;
    for (int round = 0; round < 2; ++round)
        pthread_create(&thread, NULL, worker, NULL);
    return thread;
}
int main(void)
{
    pthread_t thread = start_worker();
    pthread_join(thread, NULL);
    return shared;
}
