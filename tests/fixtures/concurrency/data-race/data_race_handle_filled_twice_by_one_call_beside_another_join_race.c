// SPDX-License-Identifier: Apache-2.0
// run hands start_two one handle for both starts, the second of which puts its identifier over the
// first one. Of run's two joins, one waits for the second writer and the other for idle: the first
// writer still runs when main reads first_count (#267).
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

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void start_idle(pthread_t* one)
{
    pthread_create(one, NULL, idle, NULL);
}

static void run(void)
{
    pthread_t thread;
    pthread_t beside;
    start_two(&thread, &thread);
    start_idle(&beside);
    pthread_join(beside, NULL);
    pthread_join(thread, NULL);
}

int main(void)
{
    run();
    return first_count + second_count;
}
