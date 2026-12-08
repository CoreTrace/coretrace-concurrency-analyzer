// SPDX-License-Identifier: Apache-2.0
// main receives the identifier the helper returns and never joins it: receiving the value ends
// nothing. Expected: main's read of shared races with the thread's write of it, and the thread is
// not joined.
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
    (void)thread;
    return shared;
}
