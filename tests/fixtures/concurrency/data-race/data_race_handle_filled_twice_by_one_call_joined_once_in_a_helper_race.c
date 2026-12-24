// SPDX-License-Identifier: Apache-2.0
// run hands start_two one handle for both starts: the second start puts its identifier over the
// first one, and run's join waits for the second writer. The first one still runs when main reads
// first_count (#267).
// Expected: one data race, main's read of first_count against first_writer's increment, and one
// missing join, of the first writer.
#include <pthread.h>
#include <stddef.h>

static int first_count;
static int second_count;

static void* first_writer(void* argument)
{
    (void)argument;
    first_count += 1;
    return NULL;
}

static void* second_writer(void* argument)
{
    (void)argument;
    second_count += 1;
    return NULL;
}

static void start_two(pthread_t* one, pthread_t* other)
{
    pthread_create(one, NULL, first_writer, NULL);
    pthread_create(other, NULL, second_writer, NULL);
}

static void run(void)
{
    pthread_t thread;
    start_two(&thread, &thread);
    pthread_join(thread, NULL);
}

int main(void)
{
    run();
    return first_count + second_count;
}
