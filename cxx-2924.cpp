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
    std::string text;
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
    (void)argument;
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

static int run(void)
{
    holder->text = std::to_string(other);
    current = holder;
    holder->count = 0;
    holder->seen = 0;
    pthread_create(&holder->thread, NULL, work, &other);
    pthread_t beside;
    pthread_create(&beside, NULL, rest, NULL);
    pthread_t started = holder->thread;
    pthread_join(started, NULL);
    pthread_join(beside, NULL);
    int result = 0;
    result += shared;
    return result;
}

int main(void)
{
    return run() + run();
}
