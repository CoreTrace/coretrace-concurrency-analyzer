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
    std::mutex lock;
    struct { int a; int b; } inner;
    std::string text;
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
    {
    std::lock_guard<std::mutex> held(task.lock);
    task.seen = 5;
    }
    printf("%s\n", task.text.c_str());
    shared += 1;
    return NULL;
}

static int run(void)
{
    task.text = std::to_string(other);
    task.count = 0;
    task.seen = 0;
    pthread_create(&task.thread, NULL, work, &other);
    pthread_join(task.thread, NULL);
    int result = 0;
    result += task.count;
    return result;
}

int main(void)
{
    return run() + run();
}
