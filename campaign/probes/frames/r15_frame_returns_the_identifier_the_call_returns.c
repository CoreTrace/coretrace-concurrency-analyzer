// Truth: nothing: main joins the identifier saved before the thread could replace it.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
};

static int shared;
static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* run(void* argument)
{
    (void)argument;
    return NULL;
}

static void* rewriting(void* argument)
{
    struct Task* task = argument;
    pthread_mutex_lock(&handles);
    task->thread = task->spare;
    pthread_mutex_unlock(&handles);
    shared += 1;
    return NULL;
}

static void join(struct Task* task)
{
    pthread_mutex_lock(&handles);
    pthread_t joined = task->thread;
    pthread_mutex_unlock(&handles);
    pthread_join(joined, NULL);
}

static void start(struct Task* task, struct Task* other)
{
    pthread_mutex_lock(&handles);
    pthread_create(&task->thread, NULL, rewriting, other);
    pthread_mutex_unlock(&handles);
}

static void start_own(struct Task* task)
{
    pthread_mutex_lock(&handles);
    pthread_create(&task->thread, NULL, rewriting, task);
    pthread_mutex_unlock(&handles);
}

static pthread_t start_returning(struct Task* task)
{
    pthread_mutex_lock(&handles);
    pthread_create(&task->thread, NULL, rewriting, task);
    pthread_t saved = task->thread;
    pthread_mutex_unlock(&handles);
    return saved;
}

static pthread_t outer(struct Task* task, struct Task* other)
{
    pthread_t mine;
    (void)other;
    pthread_create(&mine, NULL, run, NULL);
    pthread_t started = start_returning(task);
    pthread_join(mine, NULL);
    return started;
}

int main(void)
{
    struct Task task = {0};
    struct Task other = {0};
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&other.spare, NULL, idle, NULL);
    pthread_t started = outer(&task, &other);
    pthread_join(started, NULL);
    int seen = shared;
    pthread_join(task.spare, NULL);
    pthread_join(other.spare, NULL);
    return seen;
}
