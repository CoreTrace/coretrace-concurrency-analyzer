// SPDX-License-Identifier: Apache-2.0
// Other units may name the task, which keeps its own address. The writer catches an exception and
// prints what it says, has the library sort an array by a function of this unit, release an object
// it made, and print. None of that code replaces the handle: what a handler catches is no address
// of the task, the virtual functions called on it are those of its class, the ones the library
// calls on its own objects are those of its classes, and nothing runs those of Reset, which only
// another unit calls (#241, #267).
// Expected: no data race and no missing join.
#include <algorithm>
#include <array>
#include <exception>
#include <iostream>
#include <memory>
#include <pthread.h>
#include <stdexcept>
#include <string>

struct Task
{
    Task* self = nullptr;
    int count = 0;
    std::string text = "a";
    pthread_t thread{};
};

struct Step
{
    virtual ~Step() = default;
    virtual void run() = 0;
};

Task task;
static pthread_t spare;
static int shared;

struct Reset : Step
{
    void run() override
    {
        task.thread = spare;
    }
};

Reset reset;

static bool descending(int one, int other)
{
    return one > other;
}

static void* writer(void* argument)
{
    static_cast<void>(argument);
    try
    {
        if (task.text.empty())
            throw std::runtime_error("no text");
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << "\n";
    }
    std::array<int, 2> values{1, 2};
    std::sort(values.begin(), values.end(), descending);
    const std::shared_ptr<int> made = std::make_shared<int>(values.front());
    std::cout << *made << task.count << std::endl;
    shared += 1;
    return nullptr;
}

int main()
{
    task.self = &task;
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
