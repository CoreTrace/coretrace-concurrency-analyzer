// SPDX-License-Identifier: Apache-2.0
// This unit's notify swaps the handles of the task published designates, under the lock main reads
// them under (#241).
#include "task.h"

extern struct Task* published;

void notify(void)
{
    pthread_mutex_lock(&handles);
    published->thread = published->spare;
    published->spare = pthread_self();
    pthread_mutex_unlock(&handles);
}
