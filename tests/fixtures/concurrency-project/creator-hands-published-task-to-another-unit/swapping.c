// SPDX-License-Identifier: Apache-2.0
// Swaps the handles through the copy the thread left in the task it is handed (#241).
#include "task.h"

#include <string.h>

void swap_published(struct Task* task)
{
    struct Task* copy = task->for_peer;
    pthread_t first;
    memcpy(&first, &copy->thread, sizeof first);
    memcpy(&copy->thread, &spare, sizeof spare);
    memcpy(&spare, &first, sizeof first);
}
