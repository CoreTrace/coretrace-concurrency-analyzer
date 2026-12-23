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
    printf("%s\n", task.text.c_str());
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
    task.text = std::to_string(other);
    current = &task;
    task.count = 0;
    task.seen = 0;
    start(&task);
    elsewhere();
    stop(&task);
    int result = 0;
    result += shared;
    return result;
}
