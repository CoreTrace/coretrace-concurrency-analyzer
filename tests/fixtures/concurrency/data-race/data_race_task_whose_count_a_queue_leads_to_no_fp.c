// SPDX-License-Identifier: Apache-2.0
// main pushes the address of the task in a queue that has a name, and the writer counts in the task
// it pops. The name and the numbers beside the tasks hold no part of an address: main's join ends
// the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>
#include <string.h>

struct Task
{
    int count;
    pthread_t thread;
};

struct Queue
{
    int head;
    int count;
    struct Task* tasks[8];
    char name[8];
};

static struct Task task;
static struct Queue queue;
static int shared;

static void push(struct Task* one)
{
    if (queue.name[queue.count % 8] == 0)
        strcpy(queue.name, "tasks");
    queue.tasks[(queue.head + queue.count) % 8] = one;
    ++queue.count;
}

static struct Task* pop(void)
{
    struct Task* one = queue.tasks[queue.head];
    queue.head = (queue.head + 1) % 8;
    --queue.count;
    return strcmp(queue.name, "tasks") == 0 ? one : &task;
}

static void* writer(void* argument)
{
    (void)argument;
    pop()->count += 1;
    shared += 1;
    return NULL;
}

int main(void)
{
    push(&task);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
