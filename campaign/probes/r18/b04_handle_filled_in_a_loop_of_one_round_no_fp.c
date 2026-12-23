// SPDX-License-Identifier: Apache-2.0
// main starts a writer into one handle in a loop of 1 round(s), then joins the handle once.
// Truth: 0 races, 0 missing joins.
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
    for (int round = 0; round < 1; ++round)
        pthread_create(&handle, NULL, writer, NULL);
    pthread_join(handle, NULL);
    return shared;
}
