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
struct Slot { int number; Task* one; };
static Slot slots[4];
static Slot* where;
static int total;
static void* idle(void* argument) { return argument; }
static void* writer(void*)
{
    where[1].one->thread = spare;
    shared += 1;
    return nullptr;
}
int main()
{
    where = slots;
    for (int i = 0; i < 4; ++i)
        total += where[i].number;
    where[1].one = &task;
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
