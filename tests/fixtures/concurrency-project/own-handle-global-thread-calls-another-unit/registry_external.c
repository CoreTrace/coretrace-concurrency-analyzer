// SPDX-License-Identifier: Apache-2.0
// This unit points registry at a task in a global any unit may name, though main's unit does not,
// and its notify swaps that task's handle and the spare's, under the lock main reads them under
// (#241).
#include "task.h"

struct Task shelf;
struct Task* registry = &shelf;

void notify(void)
{
    pthread_mutex_lock(&handles);
    shelf.thread = shelf.spare;
    shelf.spare = pthread_self();
    pthread_mutex_unlock(&handles);
}
