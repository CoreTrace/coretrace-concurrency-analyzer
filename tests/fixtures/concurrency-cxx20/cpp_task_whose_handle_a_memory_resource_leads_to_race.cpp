// SPDX-License-Identifier: Apache-2.0
// main makes the task the memory resource of the library, which keeps its address where nothing
// names. The writer asks for that resource, and through it puts the identifier of idle in its own
// handle, under the lock main reads it with: main's join may wait for idle while the writer still
// runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <cstddef>
#include <memory_resource>
#include <new>
#include <pthread.h>

struct Task : std::pmr::memory_resource
{
    int count = 0;
    pthread_t thread{};

    void* do_allocate(std::size_t bytes, std::size_t) override
    {
        return ::operator new(bytes);
    }
    void do_deallocate(void* at, std::size_t, std::size_t) override
    {
        ::operator delete(at);
    }
    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override
    {
        return this == &other;
    }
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
    static_cast<Task*>(std::pmr::get_default_resource())->thread = spare;
    pthread_mutex_unlock(&guard);
    shared += 1;
    return argument;
}

int main()
{
    std::pmr::set_default_resource(&task);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_mutex_lock(&guard);
    const pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, nullptr);
    return shared;
}
