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
    std::string name;
    char label[8];
    pthread_t thread;
};

void elsewhere(void);
static struct Task storage;
static struct Task* const holder = &storage;
static struct Task* current;
static int shared;
static int other;
static int total;
static int total_length;
static std::mutex guard;

static void* work(void* argument)
{
    struct Task* task = static_cast<struct Task*>(argument);
    elsewhere();
    {
    std::lock_guard<std::mutex> held(guard);
    total += 1;
    }
    shared += 1;
    return NULL;
}

static void start(struct Task* one)
{
    pthread_create(&one->thread, NULL, work, one);
}

static void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
}

int main(void)
{
    current = holder;
    holder->count = 0;
    holder->seen = 0;
    holder->name = "worker";
    holder->label[0] = 0;
    start(holder);
    stop(holder);
    start(holder);
    stop(holder);
    int result = 0;
    result += shared;
    return result;
}
