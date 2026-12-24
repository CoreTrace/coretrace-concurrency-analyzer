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
#if __cplusplus >= 202002L
using View = std::span<Task*>;
#else
using View = std::vector<Task*>::iterator;
#endif
Task* places[2];
void aim(View& view);
static View view;
static void* idle(void* argument) { return argument; }
static void* writer(void*)
{
    if (places[0] != nullptr)
        places[0]->thread = spare;
    shared += 1;
    return nullptr;
}
int main()
{
    aim(view);
    view[0] = &task;
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
