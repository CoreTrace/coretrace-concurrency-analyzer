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
static std::vector<Task*> list(1);
static bool before(Task* one, Task* other) { other->thread = spare; return one < other; }
static int found(Task* one) { return std::binary_search(list.begin(), list.end(), one, before); }
static void* idle(void* argument) { return argument; }
static void* writer(void*)
{
    found(&task);
    shared += 1;
    return nullptr;
}
int main()
{
    list[0] = &task;
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
