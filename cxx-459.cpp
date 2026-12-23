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
    struct Link waiting;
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
    task.count += 1;
    if (task.waiting.next != &task.waiting)
        return NULL;
    printf("%s\n", task.text.c_str());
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
    if (pthread_create(&one->thread, NULL, work, NULL) != 0)
        abort();
}

int main(void)
{
    task.text = std::to_string(other);
    task.count = 0;
    task.seen = 0;
    task.waiting.next = &task.waiting;
    task.waiting.previous = &task.waiting;
    start(&task);
    pthread_t beside;
    pthread_create(&beside, NULL, rest, NULL);
    pthread_join(task.thread, NULL);
    pthread_join(beside, NULL);
    int result = 0;
    result += task.count;
    return result;
}
