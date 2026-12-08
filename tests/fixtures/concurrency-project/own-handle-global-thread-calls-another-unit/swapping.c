// SPDX-License-Identifier: Apache-2.0
// This unit's notify swaps the handle of holder and the spare's, under the lock main reads them
// under (#241).
#include "task.h"

void notify(void)
{
    pthread_mutex_lock(&handles);
    holder.thread = holder.spare;
    holder.spare = pthread_self();
    pthread_mutex_unlock(&handles);
}
