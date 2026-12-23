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
    std::mutex lock;
    std::string text;
    std::condition_variable ready;
    std::mutex ready_lock;
    int is_ready;
};

void elsewhere(void);
static struct Task* current;
static int shared;
static int other;
static int total;
static int total_length;
static std::mutex guard;

static void* work(void* argument)
{
    (void)argument;
    elsewhere();
    if (current == NULL)
        return NULL;
    shared += 1;
    return NULL;
}

static void start(struct Task* one)
{
    if (pthread_create(&one->thread, NULL, work, NULL) != 0)
        abort();
}

static void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
}

int main(void)
{
    struct Task task;
    do
    {
        task.text = "worker";
        task.is_ready = 0;
        current = &task;
        task.count = 0;
        task.seen = 0;
        start(&task);
        stop(&task);
        start(&task);
        stop(&task);
    } while (shared < 5);
    int result = 0;
    result += shared;
    return result;
}
