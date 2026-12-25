// Truth: 1/1
#include <algorithm>
#include <any>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <future>
#include <iterator>
#include <memory>
#include <memory_resource>
#include <new>
#include <optional>
#include <pthread.h>
#include <string>
#include <tuple>
#include <utility>
#include <vector>
#if __cplusplus >= 202002L
#include <span>
#endif
struct Task { int count = 0; pthread_t thread{}; };
static Task task;
static int shared;
static pthread_t spare;
struct Keeps { Task** at; Keeps(Task*& from) : at(&from) {} };
static Task other;
static void* idle(void* argument) { return argument; }
static void* writer(void*)
{
    (void)0;
    shared += 1;
    return nullptr;
}
int main()
{
    Task* one = &task;
    std::pair<int, Keeps> kept(1, one);
    pthread_create(&other.thread, nullptr, idle, nullptr);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    *kept.second.at = &other;
    pthread_join(one->thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
