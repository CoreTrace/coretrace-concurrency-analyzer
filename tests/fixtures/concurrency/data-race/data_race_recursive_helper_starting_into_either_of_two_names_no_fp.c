// SPDX-License-Identifier: Apache-2.0
// start_one hands itself its two places in turn, then starts one thread into the first. run hands
// it one handle for both and joins it: no other thread was started there (#267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>

static int first_count;

static void* first_writer(void* argument)
{
    (void)argument;
    first_count += 1;
    return NULL;
}

static void start_one(pthread_t* one, pthread_t* other, int depth)
{
    if (depth > 0)
    {
        start_one(other, one, depth - 1);
        return;
    }
    pthread_create(one, NULL, first_writer, NULL);
}

static void run(void)
{
    pthread_t thread;
    start_one(&thread, &thread, 3);
    pthread_join(thread, NULL);
}

int main(void)
{
    run();
    return first_count;
}
