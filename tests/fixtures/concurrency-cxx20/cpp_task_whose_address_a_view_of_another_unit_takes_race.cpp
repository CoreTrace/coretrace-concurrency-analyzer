// SPDX-License-Identifier: Apache-2.0
// A function of another unit makes a view lead where that unit chooses, and main puts the address
// of the task there. The writer finds it in an array that unit may name, and puts the identifier of
// idle in its own handle, under the lock main reads it with: main's join may wait for idle while
// the writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <pthread.h>
#include <span>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

static Task task;
Task* places[2];
static std::span<Task*> view;
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

void aim(std::span<Task*>& to);

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    pthread_mutex_lock(&guard);
    if (places[0] != nullptr)
        places[0]->thread = spare;
    pthread_mutex_unlock(&guard);
    shared += 1;
    return argument;
}

int main()
{
    aim(view);
    view.front() = &task;
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_mutex_lock(&guard);
    const pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, nullptr);
    return shared;
}
