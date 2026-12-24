// SPDX-License-Identifier: Apache-2.0
// The writer prints and changes the names of the workers of the pool that holds its handle, one an
// index picks and each in turn, under the lock main reads its handle with: the library writes the
// string it is handed, in any element, and no handle. main's join ends the writer before main reads
// shared (#241, #267).
// Expected: no data race and no missing join.
#include <iostream>
#include <pthread.h>
#include <string>

struct Worker
{
    int done = 0;
    std::string name = "worker";
    pthread_t thread{};
};

static Worker workers[4];
static int next;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static void* writer(void* argument)
{
    static_cast<void>(argument);
    pthread_mutex_lock(&guard);
    std::cout << workers[next & 3].name << "\n";
    for (Worker& one : workers)
        one.name += "s";
    pthread_mutex_unlock(&guard);
    shared += 1;
    return nullptr;
}

int main()
{
    pthread_create(&workers[1].thread, nullptr, writer, nullptr);
    pthread_mutex_lock(&guard);
    const pthread_t started = workers[1].thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, nullptr);
    return shared;
}
