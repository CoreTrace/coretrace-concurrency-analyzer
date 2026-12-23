// Truth: 1
#include <array>
#include <iostream>
#include <map>
#include <memory>
#include <pthread.h>
#include <string>
#include <utility>
#include <vector>
struct Worker { int count = 0; int done = 0; pthread_t thread{}; std::string name = "a"; std::vector<int> results; };
struct Pool { int size = 4; Worker workers[4]; };
static Pool pool;
static Worker crew[4];
static std::array<Worker, 4> fixed;
static std::vector<Worker> many(4);
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;
static pthread_t spare;
static void* idle(void* argument) { return argument; }
static void mark(Worker& one) { one.done = 1; one.name += "b"; }
static void replace(Worker& one) { one.thread = spare; }
static void* writer(void* argument)
{
    (void)argument;
    pthread_mutex_lock(&guard);
    Worker other; other.thread = spare; crew[pool.size & 3] = std::move(other);
    pthread_mutex_unlock(&guard);
    shared += 1;
    return nullptr;
}
int main()
{
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&crew[0].thread, nullptr, writer, nullptr);
    pthread_mutex_lock(&guard);
    pthread_t started = crew[0].thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
