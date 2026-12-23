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
    std::string name;
    char label[8];
    struct { int a; int b; } inner;
    std::string text;
    pthread_t thread;
};

void elsewhere(void);
struct Task task;
static struct Task* current;
static int shared;
static int other;
static int total;
static int total_length;
static std::mutex guard;

static void* work(void* argument)
{
    (void)argument;
    task.inner.b = 4;
    printf("%s\n", task.text.c_str());
    if (current == NULL)
        return NULL;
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
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_create(&one->thread, &attributes, work, &other);
}

int main(void)
{
    task.text = std::to_string(other);
    current = &task;
    task.count = 0;
    task.seen = 0;
    task.name = "worker";
    task.label[0] = 0;
    start(&task);
    pthread_t beside;
    pthread_create(&beside, NULL, rest, NULL);
    pthread_t started = task.thread;
    pthread_join(started, NULL);
    pthread_join(beside, NULL);
    int result = 0;
    result += shared;
    result += task.count;
    return result;
}
