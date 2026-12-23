// SPDX-License-Identifier: Apache-2.0
// The writer has std::call_once run a lambda that puts the identifier of idle in the writer's
// handle: the library hands that lambda on to the runtime, which this unit does not show. It does
// so under the lock main reads the handle with: main's join may wait for idle while the writer
// still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <mutex>
#include <pthread.h>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

static Task task;
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static void* idle(void* argument)
{
    return argument;
}

static std::once_flag once;

static void* writer(void* argument)
{
    static_cast<void>(argument);
    std::call_once(once,
                   []
                   {
                       pthread_mutex_lock(&guard);
                       task.thread = spare;
                       pthread_mutex_unlock(&guard);
                   });
    shared += 1;
    return nullptr;
}

int main()
{
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_mutex_lock(&guard);
    const pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, nullptr);
    return shared;
}
