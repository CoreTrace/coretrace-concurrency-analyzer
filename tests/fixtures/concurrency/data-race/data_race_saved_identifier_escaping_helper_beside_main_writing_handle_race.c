// SPDX-License-Identifier: Apache-2.0
// run_task saves the identifier of rewriting under the gate and joins that copy; hook hands its
// address to other units, which may run it on a thread of their own beside main. After its own
// call, main starts idle and installs its identifier in the handle without the gate: written
// between another thread's creation and copy, the copy names idle, that thread's join ends idle,
// and rewriting runs on. Each run of run_task joins one thread, once (#241). Expected: run_task's
// read of shared and main's write of the handle race with rewriting, and idle is not certainly
// joined.
#include <pthread.h>
#include <stddef.h>
struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
};
static struct Task holder;
static int shared;
static pthread_mutex_t gate = PTHREAD_MUTEX_INITIALIZER;
static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}
static void* rewriting(void* argument)
{
    struct Task* task = argument;
    pthread_mutex_lock(&gate);
    task->thread = task->spare;
    pthread_mutex_unlock(&gate);
    shared += 1;
    return NULL;
}
int run_task(void)
{
    pthread_mutex_lock(&gate);
    pthread_create(&holder.thread, NULL, rewriting, &holder);
    pthread_t saved = holder.thread;
    pthread_mutex_unlock(&gate);
    pthread_join(saved, NULL);
    return shared;
}
int (*hook)(void) = run_task;
int main(void)
{
    int seen = run_task();
    pthread_t spare;
    pthread_create(&spare, NULL, idle, NULL);
    holder.thread = spare;
    return seen;
}
