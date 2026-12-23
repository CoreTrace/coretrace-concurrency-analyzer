#include <condition_variable>
#include <mutex>
#include <pthread.h>
#include <stdio.h>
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
    struct { int a; int b; } inner;
    char text[16];
    std::condition_variable ready;
    std::mutex ready_lock;
    int is_ready;
};

void elsewhere(void);
struct Task task;
static int shared;
static int other;
static int total;
static int total_length;
static std::mutex guard;

static void* work(void* argument)
{
    (void)argument;
    task.inner.b = 4;
    if (task.target != NULL)
        *task.target = 6;
    {
    std::lock_guard<std::mutex> held(task.ready_lock);
    task.is_ready = 1;
    task.ready.notify_one();
    }
    total_length = (int)strlen(task.text);
    shared += 1;
    return NULL;
}

static void start(struct Task* one)
{
    if (pthread_create(&one->thread, NULL, work, NULL) != 0)
        abort();
}

static void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
}

int main(void)
{
    int again = 1;
    while (again)
    {
        strcpy(task.text, "worker");
        task.is_ready = 0;
        task.count = 0;
        task.seen = 0;
        task.target = NULL;
        start(&task);
        stop(&task);
        start(&task);
        {
        std::unique_lock<std::mutex> held(task.ready_lock);
        while (!task.is_ready)
            task.ready.wait(held);
        }
        stop(&task);
        again = shared < 5;
    }
    int result = 0;
    result += shared;
    return result;
}
