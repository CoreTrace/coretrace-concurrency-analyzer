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
static Task* array[1];
static std::vector<Task*> out(1);
#if __cplusplus >= 202002L
static void fill(std::span<Task*> all) { std::ranges::copy(all, out.begin()); }
#else
static void fill(Task* (&all)[1]) { std::copy(std::begin(all), std::end(all), out.begin()); }
#endif
static void* idle(void* argument) { return argument; }
static void* writer(void*)
{
    out[0]->thread = spare;
    shared += 1;
    return nullptr;
}
int main()
{
    array[0] = &task;
    fill(array);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
