// SPDX-License-Identifier: Apache-2.0
// The helper saves the writer's identifier under the gate and returns it, and main joins that copy;
// launch, which the other unit defines, has started a thread installing the spare's identifier in
// the handle without the gate. Written before the copy, the copy names idle, main's join ends idle
// and the writer runs on; written after it, the join ends the writer and idle is never joined. Each
// run joins one of them, once, and finish joins the other unit's thread (#241).
#include "task.h"

#include <stddef.h>

struct Task holder;

static int shared;
static pthread_mutex_t gate = PTHREAD_MUTEX_INITIALIZER;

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
    pthread_t saved = holder.thread;
    pthread_mutex_unlock(&gate);
    return saved;
}

int main(void)
{
    launch();
    pthread_t saved = start();
    pthread_join(saved, NULL);
    int seen = shared;
    finish();
    return seen;
}
