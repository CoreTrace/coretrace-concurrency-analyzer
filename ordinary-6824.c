#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct Link { struct Link* next; struct Link* previous; };
struct Task
{
    int count;
    pthread_t thread;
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
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;

static void* work(void* argument)
{
    struct Task* handed = argument;
    (void)handed;
    task.count += 1;
    if (task.target != NULL)
        *task.target = 6;
    shared += 1;
    return NULL;
}

int main(void)
{
    current = &task;
    task.count = 0;
    task.seen = 0;
    task.target = NULL;
    if (pthread_create(&task.thread, NULL, work, &task) != 0)
        abort();
    pthread_join(task.thread, NULL);
    int result = 0;
    result += shared;
    result += task.count;
    return result;
}
