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
    std::string text;
};

void elsewhere(void);
static struct Task task;
static struct Task* current;
static int shared;
static int other;
static int total;
static int total_length;
static std::mutex guard;

static void* work(void* argument)
{
    struct Task* task = static_cast<struct Task*>(argument);
    elsewhere();
    task->count += 1;
    total_length = (int)task->text.size();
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

static void start(struct Task* one)
{
    pthread_create(&one->thread, NULL, work, one);
}

static void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
}

static void launch(struct Task* one)
{
    start(one);
}

int main(void)
{
    task.text = "worker";
    current = &task;
    task.count = 0;
    task.seen = 0;
    launch(&task);
    pthread_t beside;
    pthread_create(&beside, NULL, rest, NULL);
    stop(&task);
    pthread_join(beside, NULL);
    int result = 0;
    result += shared;
    return result;
}
