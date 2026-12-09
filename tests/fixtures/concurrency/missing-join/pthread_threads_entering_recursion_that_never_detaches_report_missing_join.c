// SPDX-License-Identifier: Apache-2.0
// Two threads run a pair of functions calling each other that never detach anything: descend
// returns without calling bounce once its depth is spent, and bounce only calls descend. Neither
// thread detaches itself, and nobody joins either. descend is weighed first, through the first
// thread, while bounce is weighed inside it: bounce must not be taken to detach for the second.
#include <pthread.h>
#include <stddef.h>

static void bounce(int depth);

static void descend(int depth)
{
    if (depth > 0)
        bounce(depth - 1);
}

static void bounce(int depth)
{
    descend(depth);
}

static void* first_worker(void* argument)
{
    descend(3);
    return argument;
}

static void* second_worker(void* argument)
{
    bounce(3);
    return argument;
}

int main(void)
{
    pthread_t first;
    pthread_t second;
    pthread_create(&first, NULL, first_worker, NULL);
    pthread_create(&second, NULL, second_worker, NULL);
    return 0;
}
