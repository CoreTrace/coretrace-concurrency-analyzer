// SPDX-License-Identifier: Apache-2.0
// A helper starts a thread into a local only it names and returns that identifier, read right after
// the creation; main joins the value it returns, which ends the thread before main reads shared.
// Expected: nothing.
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
    pthread_create(&thread, NULL, worker, NULL);
    return thread;
}
int main(void)
{
    pthread_t thread = start_worker();
    pthread_join(thread, NULL);
    return shared;
}
