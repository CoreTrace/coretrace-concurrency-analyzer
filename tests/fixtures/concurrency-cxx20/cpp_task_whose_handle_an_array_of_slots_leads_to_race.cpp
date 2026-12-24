// SPDX-License-Identifier: Apache-2.0
// main puts the address of the task in the first free slot of an array, along which a pointer
// moves. The writer takes the task from there, and puts the identifier of idle in its own handle,
// under the lock main reads it with: main's join may wait for idle while the writer still runs
// (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <array>
#include <pthread.h>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

struct Slot
{
    bool used = false;
    Task* task = nullptr;
};

static Task task;
static std::array<Slot, 4> slots;
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static void put(Task* one)
{
    for (Slot& slot : slots)
        if (!slot.used)
        {
            slot.used = true;
            slot.task = one;
            return;
        }
}

static Task* take()
{
    for (Slot& slot : slots)
        if (slot.used)
        {
            slot.used = false;
            return slot.task;
        }
    return &task;
}

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    pthread_mutex_lock(&guard);
    take()->thread = spare;
    pthread_mutex_unlock(&guard);
    shared += 1;
    return argument;
}

int main()
{
    put(&task);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_mutex_lock(&guard);
    const pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, nullptr);
    return shared;
}
