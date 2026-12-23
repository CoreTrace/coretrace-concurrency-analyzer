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
    std::mutex lock;
    std::string text;
    pthread_t thread;
    pthread_t second;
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
    printf("running\n");
    {
    std::lock_guard<std::mutex> held(guard);
    total += 1;
    }
    {
    std::lock_guard<std::mutex> held(storage.lock);
    storage.seen = 5;
    }
    printf("%s\n", storage.text.c_str());
    shared += step;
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
    pthread_create(&one->thread, NULL, work, &other);
    pthread_create(&one->second, NULL, rest, NULL);
}

void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
    pthread_join(one->second, NULL);
}

int main(void)
{
    holder->text = std::to_string(other);
    holder->count = 0;
    holder->seen = 0;
    start(holder);
    stop(holder);
    int result = 0;
    result += shared;
    result += holder->count;
    return result;
}
