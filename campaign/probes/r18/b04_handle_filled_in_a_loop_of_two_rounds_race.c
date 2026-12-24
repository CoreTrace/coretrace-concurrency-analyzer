// SPDX-License-Identifier: Apache-2.0
// main starts a writer into one handle in a loop of 2 round(s), then joins the handle once.
// Truth: 2 races (main, writer); the first writer is never joined.
#include <pthread.h>
#include <stddef.h>

static int shared;

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

static pthread_t handle;

int main(void)
{
    for (int round = 0; round < 2; ++round)
        pthread_create(&handle, NULL, writer, NULL);
    pthread_join(handle, NULL);
    return shared;
}
