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
struct Linked { Linked* next = nullptr; };
struct Other { long number = 0; };
struct Twin : Other, Linked { std::string name; int count = 0; pthread_t thread{}; };
struct Task : Other, Linked { std::string name; int count = 0; pthread_t thread{}; };
static Twin twin;
static int counted() { twin.count += 1; return twin.count; }
static Task task;
static int shared;
static pthread_t spare;
static std::shared_ptr<Linked> kept(static_cast<Linked*>(&task), [](Linked*) {});
static void* idle(void* argument) { return argument; }
static void* writer(void*)
{
    std::static_pointer_cast<Task>(kept)->thread = spare;
    shared += 1;
    return nullptr;
}
int main()
{
    counted();
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
