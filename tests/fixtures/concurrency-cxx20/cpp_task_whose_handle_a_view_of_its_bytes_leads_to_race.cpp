// SPDX-License-Identifier: Apache-2.0
// main keeps a view of the bytes of the task. Through it, the writer has the library copy there
// those of another task, whose handle holds the identifier of idle, under the lock main reads its
// own with: bytes lead to every field of the task, and main's join may wait for idle while the
// writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <algorithm>
#include <cstddef>
#include <pthread.h>
#include <span>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

static Task task;
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static Task other;
static std::span<std::byte> bytes;
static int shared;

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    static_cast<void>(argument);
    pthread_mutex_lock(&guard);
    other.thread = spare;
    const std::span<const std::byte> from = std::as_bytes(std::span<Task>(&other, 1));
    std::copy(from.begin(), from.end(), bytes.begin());
    pthread_mutex_unlock(&guard);
    shared += 1;
    return nullptr;
}

int main()
{
    bytes = std::as_writable_bytes(std::span<Task>(&task, 1));
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_mutex_lock(&guard);
    const pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, nullptr);
    return shared;
}
