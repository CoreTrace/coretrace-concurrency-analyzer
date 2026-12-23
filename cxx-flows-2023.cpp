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
    struct Link waiting;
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
    (void)argument;
    storage.count = 2;
    storage.seen = storage.count + 1;
    if (storage.waiting.next != &storage.waiting)
        return NULL;
    printf("%s\n", storage.text.c_str());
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

static void start(struct Task* one)
{
    pthread_create(&one->thread, NULL, work, &other);
    pthread_create(&one->second, NULL, rest, NULL);
}

static void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
    pthread_join(one->second, NULL);
}

int main(void)
{
    int again = 1;
    while (again)
    {
        holder->text = std::to_string(other);
        holder->count = 0;
        holder->seen = 0;
        holder->waiting.next = &holder->waiting;
        holder->waiting.previous = &holder->waiting;
        start(holder);
        stop(holder);
        start(holder);
        elsewhere();
        stop(holder);
        again = shared < 5;
    }
    int result = 0;
    result += shared;
    result += holder->count;
    return result;
}
