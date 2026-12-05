// SPDX-License-Identifier: Apache-2.0
// The helper, defined inline: every unit using it defines its own copy. It starts a thread into
// the handle of its first parameter on its second, joins it, then reads shared (#241).
#pragma once

#include <pthread.h>

struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
};

extern int shared;

inline int work(Task* task, Task* other, void* (*entry)(void*))
{
    pthread_create(&task->thread, nullptr, entry, other);
    pthread_join(task->thread, nullptr);
    return shared;
}
