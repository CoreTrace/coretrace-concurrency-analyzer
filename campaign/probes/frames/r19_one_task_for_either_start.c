// SPDX-License-Identifier: Apache-2.0
// serve starts a writer into the handle of one of its tasks or of the other, and main hands it one
// task for both: one writer is started, and main joins it before it reads shared (#241, #267).
// Expected: no data race and no missing join.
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

static void serve(struct Task* first, struct Task* second, int which)
{
    if (which)
        pthread_create(&first->thread, NULL, writer, NULL);
    else
        pthread_create(&second->thread, NULL, writer, NULL);
}

int main(int argc, char** argv)
{
    (void)argv;
    struct Task task = {0};
    serve(&task, &task, argc > 1);
    pthread_join(task.thread, NULL);
    return shared;
}
