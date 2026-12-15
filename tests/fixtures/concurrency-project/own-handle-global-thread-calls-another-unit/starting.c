// SPDX-License-Identifier: Apache-2.0
// This unit's notify starts a thread of its own, handing it the caller's identifier, and joins it;
// that thread swaps the handle of holder and the spare's, under the lock main reads them under
// (#241).
#include "task.h"

#include <stddef.h>

static void* swapping(void* argument)
{
    const pthread_t* caller = argument;
    pthread_mutex_lock(&handles);
    holder.thread = holder.spare;
    holder.spare = *caller;
    pthread_mutex_unlock(&handles);
    return NULL;
}

void notify(void)
{
    pthread_t self = pthread_self();
    pthread_t helper;
    pthread_create(&helper, NULL, swapping, &self);
    pthread_join(helper, NULL);
}
