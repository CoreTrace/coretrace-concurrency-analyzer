// SPDX-License-Identifier: Apache-2.0
// The helper hands the thread the address of the local it returns a copy of, and the thread points
// that local at another thread: the copy may name the other one. Expected: the helper's read of the
// local races with the thread's write of it, main's read of shared after its join with the thread's
// write of it; the thread, handed a local of the helper, outlives its frame, and neither it nor
// idle is certainly joined.
#include <pthread.h>
#include <stddef.h>
static int shared;
static pthread_t other;
static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}
static void* worker(void* argument)
{
    *(pthread_t*)argument = other;
    shared += 1;
    return NULL;
}
static pthread_t start_worker(void)
{
    pthread_t thread;
    pthread_create(&thread, NULL, worker, &thread);
    return thread;
}
int main(void)
{
    pthread_create(&other, NULL, idle, NULL);
    pthread_t thread = start_worker();
    pthread_join(thread, NULL);
    return shared;
}
