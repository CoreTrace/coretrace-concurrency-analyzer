// SPDX-License-Identifier: Apache-2.0
// This unit points registry at a task only it names, and its notify swaps that task's handle and
// the spare's, under the lock main reads them under (#241).
#include "task.h"

static struct Task stored;
struct Task* registry = &stored;

void notify(void)
{
    pthread_mutex_lock(&handles);
    stored.thread = stored.spare;
    stored.spare = pthread_self();
    pthread_mutex_unlock(&handles);
}
