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
struct Task { int count = 0; alignas(8) unsigned char room[16] = {}; };
static Task task;
static int shared;
static pthread_t spare;
static Task* held;
static void* idle(void* argument) { return argument; }
static void* writer(void*)
{
    std::exchange(*std::addressof(*reinterpret_cast<pthread_t*>(held->room)), spare);
    shared += 1;
    return nullptr;
}
int main()
{
    held = &task;
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&*reinterpret_cast<pthread_t*>(task.room), nullptr, writer, nullptr);
    pthread_join(*reinterpret_cast<pthread_t*>(task.room), nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
