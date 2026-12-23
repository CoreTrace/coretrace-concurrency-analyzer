// SPDX-License-Identifier: Apache-2.0
// As main.c, but the writer has the C++ library call step, which another unit defines (#241, #267).
#include <functional>
#include <pthread.h>

struct Task
{
    int count;
    pthread_t thread;
    int rounds;
};

Task task;
static int shared;

extern "C" void step();

static void* writer(void* argument)
{
    static_cast<void>(argument);
    std::invoke(step);
    shared += 1;
    return nullptr;
}

int main()
{
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
