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
    struct { int a; int b; } inner;
    std::string text;
    pthread_t thread;
    pthread_t second;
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
    (void)argument;
    storage.inner.b = 4;
    printf("%s\n", storage.text.c_str());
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

void start(struct Task* one)
{
    if (pthread_create(&one->thread, NULL, work, &other) != 0)
        abort();
    pthread_create(&one->second, NULL, rest, NULL);
}

void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
    pthread_join(one->second, NULL);
}

int main(void)
{
    for (int round = 0; round < 3; ++round)
    {
        holder->text = std::to_string(other);
        current = holder;
        holder->count = 0;
        holder->seen = 0;
        start(holder);
        stop(holder);
    }
    int result = 0;
    result += shared;
    return result;
}
