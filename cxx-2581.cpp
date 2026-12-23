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
    struct Task* handed = static_cast<struct Task*>(argument);
    (void)handed;
    task.count += 1;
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

void start(struct Task* one)
{
    if (pthread_create(&one->thread, NULL, work, one) != 0)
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
    pthread_t beside;
    pthread_create(&beside, NULL, rest, NULL);
    stop(&task);
    pthread_join(beside, NULL);
    int result = 0;
    result += shared;
    result += task.count;
    return result;
}
