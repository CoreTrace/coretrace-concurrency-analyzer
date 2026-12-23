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
    elsewhere();
    storage.count += 1;
    total_length = (int)storage.text.size();
    shared += 1;
    return NULL;
}

void start(struct Task* one)
{
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_create(&one->thread, &attributes, work, NULL);
}

void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
}

int main(void)
{
    int again = 1;
    while (again)
    {
        holder->text = "worker";
        holder->count = 0;
        holder->seen = 0;
        start(holder);
        stop(holder);
        again = shared < 5;
    }
    int result = 0;
    result += shared;
    return result;
}
