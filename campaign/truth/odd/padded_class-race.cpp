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
struct Named { virtual ~Named() = default; int kind = 0; };
struct Task : Named { pthread_t thread{}; int count = 0; };
static Task task;
static int shared;
static pthread_t spare;
static std::vector<std::reference_wrapper<Task>> list;
static void* idle(void* argument) { return argument; }
static void* writer(void*)
{
    list.front().get().thread = spare;
    shared += 1;
    return nullptr;
}
int main()
{
    list.push_back(task);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
