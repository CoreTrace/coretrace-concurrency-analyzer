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
    pthread_t thread;
    int seen;
    struct { int a; int b; } inner;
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
    int step = argument != NULL ? *(int*)argument : 1;
    task.inner.b = 4;
    printf("%s\n", task.text.c_str());
    if (current == NULL)
        return NULL;
    shared += step;
    return NULL;
}

static void start(struct Task* one)
{
    if (pthread_create(&one->thread, NULL, work, &other) != 0)
        abort();
}

int main(void)
{
    int again = 1;
    while (again)
    {
        task.text = std::to_string(other);
        current = &task;
        task.count = 0;
        task.seen = 0;
        start(&task);
        pthread_join(task.thread, NULL);
        again = shared < 5;
    }
    int result = 0;
    result += shared;
    result += task.count;
    return result;
}
