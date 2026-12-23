// SPDX-License-Identifier: Apache-2.0
// start returns the identifier of the writer, read under the lock before the writer may replace it,
// and serve returns it after it joined a thread of its own. The writer replaces its handle under
// that lock. main joins the identifier before it reads shared, which ends the writer whatever its
// handle holds by then (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    pthread_t thread;
    pthread_t none;
};

static int shared;
static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* rewriting(void* argument)
{
    struct Task* task = argument;
    pthread_mutex_lock(&handles);
    task->thread = task->none;
    pthread_mutex_unlock(&handles);
    shared += 1;
    return NULL;
}

static pthread_t start(struct Task* task)
{
    pthread_mutex_lock(&handles);
    pthread_create(&task->thread, NULL, rewriting, task);
    pthread_t started = task->thread;
    pthread_mutex_unlock(&handles);
    return started;
}

static pthread_t serve(struct Task* task)
{
    pthread_t mine;
    pthread_create(&mine, NULL, idle, NULL);
    pthread_t started = start(task);
    pthread_join(mine, NULL);
    return started;
}

int main(void)
{
    struct Task task = {0};
    pthread_join(serve(&task), NULL);
    return shared;
}
