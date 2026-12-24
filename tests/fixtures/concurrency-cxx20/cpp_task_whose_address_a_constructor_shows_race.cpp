// SPDX-License-Identifier: Apache-2.0
// The library makes, in its own memory, an object of a class that holds the address of the task,
// and whose constructor leaves its own address where other units may read it. The writer calls a
// function of another unit, which may replace its handle through that object: main's join may then
// not wait for the writer (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <list>
#include <pthread.h>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

struct Shown
{
    static Shown* last;
    Task* about;

    explicit Shown(Task* one) : about(one)
    {
        last = this;
    }
};

static Task task;
static std::list<Shown> all;
static pthread_t spare;
static int shared;

void change();

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    change();
    shared += 1;
    return argument;
}

int main()
{
    all.emplace_back(&task);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
