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
    std::string text;
    pthread_t second;
};

void elsewhere(void);
static int shared;
static int other;
static int total;
static int total_length;
static std::mutex guard;

static void* work(void* argument)
{
    (void)argument;
    elsewhere();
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

int main(void)
{
    struct Task task;
    task.text = std::to_string(other);
    task.count = 0;
    task.seen = 0;
    if (pthread_create(&task.thread, NULL, work, &other) != 0)
        abort();
    pthread_create(&task.second, NULL, rest, NULL);
    pthread_join(task.thread, NULL);
    pthread_join(task.second, NULL);
    int result = 0;
    result += shared;
    result += task.count;
    return result;
}
