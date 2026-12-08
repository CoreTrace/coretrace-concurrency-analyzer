// SPDX-License-Identifier: Apache-2.0
// The helper starts the writer into the handle under the gate, then starts idle into the same
// handle before copying it: the copy names idle, main's join of the value the helper returns ends
// idle, and the writer is never joined (#241). Expected: main's read of shared races with the
// writer, and the writer is not joined.
#include <pthread.h>
#include <stddef.h>
struct Task
{
    int value;
    pthread_t thread;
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
    shared += 1;
    return NULL;
}
static pthread_t start(void)
{
    pthread_mutex_lock(&gate);
    pthread_create(&holder.thread, NULL, writer, NULL);
    pthread_create(&holder.thread, NULL, idle, NULL);
    pthread_t saved = holder.thread;
    pthread_mutex_unlock(&gate);
    return saved;
}
int main(void)
{
    pthread_t saved = start();
    pthread_join(saved, NULL);
    return shared;
}
