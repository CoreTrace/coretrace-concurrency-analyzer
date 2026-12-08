// SPDX-License-Identifier: Apache-2.0
// This unit's notify swaps the handle of holder and the spare's through a pointer to holder it
// keeps, under the lock main reads them under (#241).
#include "task.h"

static struct Task* current = &holder;

void notify(void)
{
    pthread_mutex_lock(&handles);
    current->thread = current->spare;
    current->spare = pthread_self();
    pthread_mutex_unlock(&handles);
}
