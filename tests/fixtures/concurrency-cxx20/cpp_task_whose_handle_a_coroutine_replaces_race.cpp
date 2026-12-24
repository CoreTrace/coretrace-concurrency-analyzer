// SPDX-License-Identifier: Apache-2.0
// main starts a coroutine, which waits before it does anything. The writer has it go on: it puts
// the identifier of idle in the handle of the writer, under the lock main reads it with: main's
// join may wait for idle while the writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <coroutine>
#include <pthread.h>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

struct Step
{
    struct promise_type
    {
        Step get_return_object()
        {
            return {std::coroutine_handle<promise_type>::from_promise(*this)};
        }
        std::suspend_always initial_suspend() noexcept
        {
            return {};
        }
        std::suspend_always final_suspend() noexcept
        {
            return {};
        }
        void return_void() {}
        void unhandled_exception() {}
    };

    std::coroutine_handle<promise_type> rest;
};

static Task task;
static std::coroutine_handle<> next;
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static Step change()
{
    task.thread = spare;
    co_return;
}

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    pthread_mutex_lock(&guard);
    next.resume();
    pthread_mutex_unlock(&guard);
    shared += 1;
    return argument;
}

int main()
{
    next = change().rest;
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_mutex_lock(&guard);
    const pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, nullptr);
    return shared;
}
