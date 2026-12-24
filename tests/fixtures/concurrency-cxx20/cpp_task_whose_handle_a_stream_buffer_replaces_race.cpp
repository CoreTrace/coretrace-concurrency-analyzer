// SPDX-License-Identifier: Apache-2.0
// The writer prints on a stream whose buffer is a class of the program. The library, whose code the
// unit does not hold, calls the buffer's overflow, which puts the identifier of idle in the
// writer's handle, under the lock main reads it with. main's join may wait for idle while the
// writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <ostream>
#include <pthread.h>
#include <streambuf>
#include <string>

struct Task
{
    int count = 0;
    std::string text = "a";
    pthread_t thread{};
};

static Task task;
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
class Buffer : public std::streambuf
{
    int overflow(int character) override
    {
        pthread_mutex_lock(&guard);
        task.thread = spare;
        pthread_mutex_unlock(&guard);
        return character;
    }
};

static int shared;

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    static_cast<void>(argument);
    Buffer buffer;
    std::ostream out(&buffer);
    out << 1;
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
