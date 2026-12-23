// SPDX-License-Identifier: Apache-2.0
// run hands start_again one handle for both starts, and start_again joins the first writer before
// it starts the second one there: whichever writer the handle names, run's join waits for the last
// one running (#267).
// Expected: no data race and no missing join.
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

static void start_again(pthread_t* one, pthread_t* other, int again)
{
    pthread_create(one, NULL, first_writer, NULL);
    if (again)
    {
        pthread_join(*one, NULL);
        pthread_create(other, NULL, second_writer, NULL);
    }
}

static void run(int again)
{
    pthread_t thread;
    start_again(&thread, &thread, again);
    pthread_join(thread, NULL);
}

int main(int argc, char** argv)
{
    (void)argv;
    run(argc > 1);
    return first_count + second_count;
}
