// SPDX-License-Identifier: Apache-2.0
// A recursive helper starts the thread on one handle, joins it, then starts it on another; main
// hands two distinct tasks. Whether the thread may write its handle is asked of the callers through
// the recursion, which adds nothing to main's answer: the first thread ends before the second
// starts (#241). Expected: nothing.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    pthread_t thread;
};

static struct Task task;
static struct Task spare;
static long shared;

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

static void start(struct Task* first, struct Task* second, int depth)
{
    if (depth > 0)
    {
        start(first, second, depth - 1);
        return;
    }
    pthread_create(&first->thread, NULL, writer, NULL);
    pthread_join(first->thread, NULL);
    pthread_create(&second->thread, NULL, writer, NULL);
    pthread_join(second->thread, NULL);
}

int main(void)
{
    start(&task, &spare, 2);
    return (int)shared;
}
