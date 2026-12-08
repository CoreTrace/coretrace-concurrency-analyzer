// SPDX-License-Identifier: Apache-2.0
// launch starts idle into the spare's handle, then a thread installing the spare's identifier in
// the handle of holder without the gate; finish joins that thread (#241).
#include "task.h"

#include <stddef.h>

static pthread_t meddling;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* meddler(void* argument)
{
    (void)argument;
    holder.thread = holder.spare;
    return NULL;
}

void launch(void)
{
    pthread_create(&holder.spare, NULL, idle, NULL);
    pthread_create(&meddling, NULL, meddler, NULL);
}

void finish(void)
{
    pthread_join(meddling, NULL);
}
