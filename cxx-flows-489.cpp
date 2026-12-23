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
struct Task task;
static int shared;
static int other;
static int total;
static int total_length;
static std::mutex guard;

static void* work(void* argument)
{
    (void)argument;
    {
    std::lock_guard<std::mutex> held(guard);
    total += 1;
    }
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

static int run(void)
{
    task.text = std::to_string(other);
    task.count = 0;
    task.seen = 0;
    pthread_create(&task.thread, NULL, work, &other);
    pthread_t beside;
    pthread_create(&beside, NULL, rest, NULL);
    pthread_join(task.thread, NULL);
    pthread_join(beside, NULL);
    int result = 0;
    result += shared;
    return result;
}

int main(void)
{
    return run() + run();
}
