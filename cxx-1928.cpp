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
    guard.lock();
    total += 1;
    guard.unlock();
    if (task.target != NULL)
        *task.target = 6;
    if (current == NULL)
        return NULL;
    shared += 1;
    return NULL;
}

int main(void)
{
    current = &task;
    task.count = 0;
    task.seen = 0;
    task.target = NULL;
    if (pthread_create(&task.thread, NULL, work, &other) != 0)
        abort();
    pthread_join(task.thread, NULL);
    int result = 0;
    result += shared;
    return result;
}
