// SPDX-License-Identifier: Apache-2.0
// accept, which another unit defines, takes the task and not what the library's function of that
// name does. The writer hands it the task: it may put another identifier in the handle, main's join
// may then wait for another thread, and the writer still run (#241, #267).
// Expected: two data races, main's join reading the handle against what accept may write of the
// task, and main's read of shared against the writer's increment, and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
};

void accept(struct Task* one);
static int shared;
struct Task task;

static void* writer(void* argument)
{
    (void)argument;
    accept(&task);
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
