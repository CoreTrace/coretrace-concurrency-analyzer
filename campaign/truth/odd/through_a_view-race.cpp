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
static std::span<Task*> view(array);
#else
static std::reference_wrapper<Task*[1]> view(array);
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
#if __cplusplus >= 202002L
    std::ranges::copy(view, out.begin());
#else
    std::copy(std::begin(view.get()), std::end(view.get()), out.begin());
#endif
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
