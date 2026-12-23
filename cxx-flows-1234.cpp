#include <condition_variable>
#include <mutex>
#include <pthread.h>
#include <stdio.h>
#include <string>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct Link { struct Link* next; struct Link* previous; };
struct Task
{
    pthread_t thread;
    int count;
    int seen;
    int* target;
    std::string text;
};

void elsewhere(void);
static struct Task tasks[3];
static int shared[3];
static int other;
static int total;
static int total_length;
static std::mutex guard;

static void* work(void* argument)
{
    struct Task* task = static_cast<struct Task*>(argument);
    if (task->target != NULL)
        *task->target = 6;
    printf("%s\n", task->text.c_str());
    shared[task - tasks] = 1;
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
}

static void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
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
    for (int i = 0; i < 3; ++i)
    {
        tasks[i].text = std::to_string(other);
        tasks[i].count = 0;
        tasks[i].seen = 0;
        tasks[i].target = NULL;
        serve(&tasks[i]);
    }
    int result = 0;
    return result;
}
