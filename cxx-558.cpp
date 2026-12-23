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
    std::mutex lock;
    std::string text;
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
    int step = argument != NULL ? *(int*)argument : 1;
    storage.lock.lock();
    storage.seen = 5;
    storage.lock.unlock();
    printf("%s\n", storage.text.c_str());
    if (current == NULL)
        return NULL;
    shared += step;
    return NULL;
}

void start(struct Task* one)
{
    pthread_create(&one->thread, NULL, work, &other);
}

void stop(struct Task* one)
{
    pthread_t started = one->thread;
    pthread_join(started, NULL);
}

int main(void)
{
    holder->text = std::to_string(other);
    current = holder;
    holder->count = 0;
    holder->seen = 0;
    start(holder);
    stop(holder);
    int result = 0;
    result += shared;
    return result;
}
