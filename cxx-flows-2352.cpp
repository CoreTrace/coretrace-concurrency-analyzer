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
    struct Task* self;
    std::string text;
    pthread_t thread;
};

void elsewhere(void);
static struct Task storage;
static struct Task* const holder = &storage;
static int shared;
static int other;
static int total;
static int total_length;
static std::mutex guard;

static void* work(void* argument)
{
    int step = argument != NULL ? *(int*)argument : 1;
    elsewhere();
    guard.lock();
    total += 1;
    guard.unlock();
    if (storage.self == NULL)
        return NULL;
    printf("%s\n", storage.text.c_str());
    shared += step;
    return NULL;
}

static void start(struct Task* one)
{
    pthread_create(&one->thread, NULL, work, &other);
}

static void stop(struct Task* one)
{
    pthread_t started = one->thread;
    pthread_join(started, NULL);
}

int main(void)
{
    int again = 1;
    while (again)
    {
        holder->text = std::to_string(other);
        holder->count = 0;
        holder->seen = 0;
        holder->self = holder;
        start(holder);
        stop(holder);
        start(holder);
        stop(holder);
        again = shared < 5;
    }
    int result = 0;
    result += shared;
    result += holder->count;
    return result;
}
