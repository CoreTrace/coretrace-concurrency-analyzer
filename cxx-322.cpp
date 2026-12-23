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
    struct Task* self;
    std::string text;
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
    (void)argument;
    storage.count += 1;
    if (storage.self == NULL)
        return NULL;
    printf("%s\n", storage.text.c_str());
    shared += 1;
    return NULL;
}

static void start(struct Task* one)
{
    pthread_create(&one->thread, NULL, work, NULL);
}

static void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
}

int main(void)
{
    for (int round = 0; round < 3; ++round)
    {
        holder->text = std::to_string(other);
        holder->count = 0;
        holder->seen = 0;
        holder->self = holder;
        start(holder);
        elsewhere();
        stop(holder);
    }
    int result = 0;
    result += shared;
    return result;
}
