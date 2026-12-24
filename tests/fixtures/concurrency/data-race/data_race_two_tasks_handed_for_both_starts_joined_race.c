// SPDX-License-Identifier: Apache-2.0
// serve starts a writer into the handle of each of its tasks, and main hands it two tasks: main
// joins both writers before it reads shared (#241, #267).
// Expected: one data race, the two writers' increments, and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int rounds;
    pthread_t thread;
};

static int shared;

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

static void serve(struct Task* first, struct Task* second)
{
    pthread_create(&first->thread, NULL, writer, NULL);
    pthread_create(&second->thread, NULL, writer, NULL);
}

int main(void)
{
    struct Task task = {0};
    struct Task other = {0};
    serve(&task, &other);
    pthread_join(task.thread, NULL);
    pthread_join(other.thread, NULL);
    return shared;
}
