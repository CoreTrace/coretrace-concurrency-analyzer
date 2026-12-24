// SPDX-License-Identifier: Apache-2.0
// main puts the address of the task in a node that the node before it owns, and the writer counts
// in the task it finds by the number of its node: that number is no part of the address beside it.
// main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <memory>
#include <pthread.h>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

struct Node
{
    int number = 0;
    Task* task = nullptr;
    std::unique_ptr<Node> next;
};

static Task task;
static std::unique_ptr<Node> first;
static int shared;

static Task* find(int number)
{
    for (const Node* node = first.get(); node != nullptr; node = node->next.get())
        if (node->number == number)
            return node->task;
    return &task;
}

static void* writer(void* argument)
{
    find(1)->count += 1;
    shared += 1;
    return argument;
}

int main()
{
    first = std::make_unique<Node>();
    first->number = 1;
    first->task = &task;
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
