#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct Link { struct Link* next; struct Link* previous; };
struct Task
{
    pthread_t thread;
    pthread_t second;
    int count;
    int seen;
    const char* name;
    char label[8];
    char text[16];
    pthread_cond_t ready;
    pthread_mutex_t ready_lock;
    int is_ready;
};

void elsewhere(void);
static int shared;
static int other;
static int total;
static int total_length;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;

static void* work(void* argument)
{
    struct Task* task = argument;
    elsewhere();
    task->count = 2;
    task->seen = task->count + 1;
    pthread_mutex_lock(&task->ready_lock);
    task->is_ready = 1;
    pthread_cond_signal(&task->ready);
    pthread_mutex_unlock(&task->ready_lock);
    printf("%s\n", task->text);
    shared += 1;
    return NULL;
}

static int apart;
static void* rest(void* argument)
{
    (void)argument;
    apart += 1;
    return NULL;
}

static int beside_count;
static void* beside_work(void* argument)
{
    (void)argument;
    beside_count += 1;
    return NULL;
}

static void start(struct Task* one)
{
    pthread_create(&one->thread, NULL, work, one);
    pthread_create(&one->second, NULL, rest, NULL);
}

static void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
    pthread_join(one->second, NULL);
}

static void serve(struct Task* one)
{
    start(one);
    pthread_t mine;
    pthread_create(&mine, NULL, beside_work, NULL);
    pthread_join(mine, NULL);
    stop(one);
}

int main(void)
{
    struct Task* task = malloc(sizeof *task);
    if (task == NULL)
        return 1;
    int again = 1;
    while (again)
    {
        snprintf(task->text, sizeof task->text, "%d", other);
        pthread_cond_init(&task->ready, NULL);
        pthread_mutex_init(&task->ready_lock, NULL);
        task->is_ready = 0;
        task->count = 0;
        task->seen = 0;
        task->name = "worker";
        task->label[0] = 0;
        serve(task);
        pthread_mutex_lock(&task->ready_lock);
        while (!task->is_ready)
            pthread_cond_wait(&task->ready, &task->ready_lock);
        pthread_mutex_unlock(&task->ready_lock);
        again = shared < 5;
    }
    int result = 0;
    result += shared;
    free(task);
    return result;
}
