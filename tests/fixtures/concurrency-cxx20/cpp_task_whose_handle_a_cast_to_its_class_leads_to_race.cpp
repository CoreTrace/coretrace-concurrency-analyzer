// SPDX-License-Identifier: Apache-2.0
// A pointer of the library leads to a base of the task, which does not start it. The writer has the
// library convert it to the class of the task, and through it puts the identifier of idle in its
// own handle, under the lock main reads it with: main's join may wait for idle while the writer
// still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <memory>
#include <pthread.h>

struct Counted
{
    long number = 0;
};

struct Linked
{
    Linked* next = nullptr;
};

struct Task : Counted, Linked
{
    int count = 0;
    pthread_t thread{};
};

static Task task;
static std::shared_ptr<Linked> kept(&task, [](Linked*) {});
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
    std::static_pointer_cast<Task>(kept)->thread = spare;
    pthread_mutex_unlock(&guard);
    shared += 1;
    return argument;
}

int main()
{
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_mutex_lock(&guard);
    const pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, nullptr);
    return shared;
}
