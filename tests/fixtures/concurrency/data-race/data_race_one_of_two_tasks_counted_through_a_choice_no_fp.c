// SPDX-License-Identifier: Apache-2.0
// The writer counts in its own task or in the other one, whichever a condition picks: the count is
// the handle of neither. main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    char text[16];
    pthread_t thread;
};

static struct Task task;
static struct Task other;
static int shared;

static void* writer(void* argument)
{
    (void)argument;
    struct Task* one = other.count > 0 ? &other : &task;
    one->count += 1;
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
