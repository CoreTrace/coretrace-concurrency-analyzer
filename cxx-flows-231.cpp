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
static struct Task task;
static struct Task* current;
static int shared;
static int other;
static int total;
static int total_length;
static std::mutex guard;

static void* work(void* argument)
{
    (void)argument;
    task.count = 2;
    task.seen = task.count + 1;
    if (task.target != NULL)
        *task.target = 6;
    printf("%s\n", task.text.c_str());
    if (current == NULL)
        return NULL;
    shared += 1;
    return NULL;
}

static int run(void)
{
    task.text = std::to_string(other);
    current = &task;
    task.count = 0;
    task.seen = 0;
    task.target = NULL;
    if (pthread_create(&task.thread, NULL, work, &other) != 0)
        abort();
    elsewhere();
    pthread_join(task.thread, NULL);
    int result = 0;
    result += shared;
    result += task.count;
    return result;
}

int main(void)
{
    return run() + run();
}
