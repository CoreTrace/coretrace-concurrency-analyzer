// SPDX-License-Identifier: Apache-2.0
// send is a function of another unit here, not the library's, which takes four parameters: it may
// keep the task, and deliver, of that unit too, put another identifier in its handle. main's join
// may then wait for another thread, and the writer still run (#267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
};

void send(int channel, struct Task* one);
void deliver(void);

static struct Task task;
static int shared;

static void* writer(void* argument)
{
    (void)argument;
    deliver();
    shared += 1;
    return NULL;
}

int main(void)
{
    send(0, &task);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
