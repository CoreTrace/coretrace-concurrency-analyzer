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
    (void)argument;
    storage.count += 1;
    printf("%s\n", storage.text.c_str());
    if (current == NULL)
        return NULL;
    shared += 1;
    return NULL;
}

static int run(void)
{
    holder->text = std::to_string(other);
    current = holder;
    holder->count = 0;
    holder->seen = 0;
    pthread_create(&holder->thread, NULL, work, NULL);
    pthread_join(holder->thread, NULL);
    int result = 0;
    result += shared;
    result += holder->count;
    return result;
}

int main(void)
{
    return run() + run();
}
