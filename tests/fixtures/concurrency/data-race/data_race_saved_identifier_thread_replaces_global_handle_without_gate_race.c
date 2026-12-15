// SPDX-License-Identifier: Apache-2.0
// The helper saves the writer's identifier under the gate, but the writer, handed nothing, installs
// the spare's identifier in the global holding its handle without the gate. Written before the
// copy, the copy names idle, main's join ends idle and the writer runs on; written after it, the
// join ends the writer and idle is never joined. Each run joins one thread, once (#241).
// Expected: the copy races with the writer's write of the handle, main's read of shared races
// with the writer, and neither the writer nor idle is certainly joined.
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
static void* writer(void* argument)
{
    (void)argument;
    holder.thread = holder.spare;
    shared += 1;
    return NULL;
}
static pthread_t start(void)
{
    pthread_mutex_lock(&gate);
    pthread_create(&holder.thread, NULL, writer, NULL);
    pthread_t saved = holder.thread;
    pthread_mutex_unlock(&gate);
    return saved;
}
int main(void)
{
    pthread_create(&holder.spare, NULL, idle, NULL);
    pthread_t saved = start();
    pthread_join(saved, NULL);
    return shared;
}
