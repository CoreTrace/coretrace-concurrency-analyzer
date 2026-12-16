// SPDX-License-Identifier: Apache-2.0
// run_other starts a thread writing shared and reads shared before joining it. No call of
// run_other shows in this unit: it runs on main's initial thread, which the other unit tells
// (#241).
#include <pthread.h>
#include <stddef.h>

extern int shared;

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

void run_other(void)
{
    pthread_t thread;
    pthread_create(&thread, NULL, writer, NULL);
    int seen = shared;
    pthread_join(thread, NULL);
    (void)seen;
}
