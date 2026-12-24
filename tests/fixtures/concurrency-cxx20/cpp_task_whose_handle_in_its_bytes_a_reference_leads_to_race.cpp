// SPDX-License-Identifier: Apache-2.0
// The handle lies in bytes of the task. Through the reference the library gives, the writer puts
// the identifier of idle there, under the lock main reads it with: main's join may wait for idle
// while the writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <functional>
#include <pthread.h>

struct Task
{
    int count = 0;
    alignas(pthread_t) unsigned char room[sizeof(pthread_t)] = {};
};

static Task task;
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    pthread_mutex_lock(&guard);
    std::ref(*reinterpret_cast<pthread_t*>(task.room)).get() = spare;
    pthread_mutex_unlock(&guard);
    shared += 1;
    return argument;
}

int main()
{
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&*reinterpret_cast<pthread_t*>(task.room), nullptr, writer, nullptr);
    pthread_mutex_lock(&guard);
    const pthread_t started = *reinterpret_cast<pthread_t*>(task.room);
    pthread_mutex_unlock(&guard);
    pthread_join(started, nullptr);
    return shared;
}
