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
    int count;
    int seen;
    std::string text;
    pthread_t thread;
};

void elsewhere(void);
static struct Task* current;
static int shared;
static int other;
static int total;
static int total_length;
static std::mutex guard;

static void* work(void* argument)
{
    (void)argument;
    elsewhere();
    {
    std::lock_guard<std::mutex> held(guard);
    total += 1;
    }
    if (current == NULL)
        return NULL;
    shared += 1;
    return NULL;
}

void start(struct Task* one)
{
    if (pthread_create(&one->thread, NULL, work, &other) != 0)
        abort();
}

void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
}

int main(void)
{
    struct Task task;
    int again = 1;
    while (again)
    {
        task.text = "worker";
        current = &task;
        task.count = 0;
        task.seen = 0;
        start(&task);
        stop(&task);
        again = shared < 5;
    }
    int result = 0;
    result += shared;
    result += task.count;
    return result;
}
