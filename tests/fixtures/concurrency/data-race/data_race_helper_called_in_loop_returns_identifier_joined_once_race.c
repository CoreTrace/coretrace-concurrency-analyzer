// SPDX-License-Identifier: Apache-2.0
// main calls the helper twice in a loop, keeps in last the identifier each call returns, read right
// after the creation from a local only the helper names, and joins the last one only: the value
// names the thread of the last call alone, and the first is never joined (#241). Expected: the two
// workers race on shared, main's read of shared races with them, and the first worker is not
// joined.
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
    pthread_t last;
    for (int round = 0; round < 2; ++round)
        last = start_worker();
    pthread_join(last, NULL);
    return shared;
}
