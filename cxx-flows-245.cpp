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
    std::condition_variable ready;
    std::mutex ready_lock;
    int is_ready;
    pthread_t second;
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
    printf("running\n");
    if (task.waiting.next != &task.waiting)
        return NULL;
    {
    std::lock_guard<std::mutex> held(task.ready_lock);
    task.is_ready = 1;
    task.ready.notify_one();
    }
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

static int beside_count;
static void* beside_work(void* argument)
{
    (void)argument;
    beside_count += 1;
    return NULL;
}

static void start(struct Task* one)
{
    if (pthread_create(&one->thread, NULL, work, &other) != 0)
        abort();
    pthread_create(&one->second, NULL, rest, NULL);
}

static void stop(struct Task* one)
{
    pthread_t started = one->thread;
    pthread_join(started, NULL);
    pthread_join(one->second, NULL);
}

static void serve(struct Task* one)
{
    start(one);
    pthread_t mine;
    pthread_create(&mine, NULL, beside_work, NULL);
    pthread_join(mine, NULL);
    stop(one);
}

int main(void)
{
    task.text = std::to_string(other);
    task.is_ready = 0;
    current = &task;
    task.count = 0;
    task.seen = 0;
    task.waiting.next = &task.waiting;
    task.waiting.previous = &task.waiting;
    serve(&task);
    {
    std::unique_lock<std::mutex> held(task.ready_lock);
    while (!task.is_ready)
        task.ready.wait(held);
    }
    int result = 0;
    result += shared;
    return result;
}
