// SPDX-License-Identifier: Apache-2.0
// run_other starts a thread writing shared and reads shared once it has joined it (#241).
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
    pthread_join(thread, NULL);
    int seen = shared;
    (void)seen;
}
