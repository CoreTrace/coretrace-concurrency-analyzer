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
    std::condition_variable ready;
    std::mutex ready_lock;
    int is_ready;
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
    storage.count += 1;
    storage.ready_lock.lock();
    storage.is_ready = 1;
    storage.ready.notify_one();
    storage.ready_lock.unlock();
    printf("%s\n", storage.text.c_str());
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
    do
    {
        holder->text = std::to_string(other);
        holder->is_ready = 0;
        current = holder;
        holder->count = 0;
        holder->seen = 0;
        start(holder);
        stop(holder);
        start(holder);
        elsewhere();
        {
        std::unique_lock<std::mutex> held(holder->ready_lock);
        while (!holder->is_ready)
            holder->ready.wait(held);
        }
        stop(holder);
    } while (shared < 5);
    int result = 0;
    result += shared;
    result += holder->count;
    return result;
}
