// SPDX-License-Identifier: Apache-2.0
// This unit hands work one object for both parameters, and starts no thread. The spare handle
// names this thread: the join in work fails at once (EDEADLK), and its read of shared races with
// the thread work starts, which this unit joins last, through the spare's handle (#241).
#include "task.h"

void run_other(void)
{
    struct Task mine = {0};
    mine.spare = pthread_self();
    work(&mine, &mine);
    pthread_mutex_lock(&handles);
    pthread_t spare = mine.spare;
    pthread_mutex_unlock(&handles);
    pthread_join(spare, NULL);
}
