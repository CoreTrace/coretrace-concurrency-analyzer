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
struct Task : std::pmr::memory_resource { int count = 0; pthread_t thread{}; void* do_allocate(std::size_t bytes, std::size_t) override { return ::operator new(bytes); } void do_deallocate(void* at, std::size_t, std::size_t) override { ::operator delete(at); } bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override { return this == &other; } };
static Task task;
static int shared;
static pthread_t spare;

static void* idle(void* argument) { return argument; }
static void* writer(void*)
{
    static_cast<Task*>(std::pmr::get_default_resource())->thread = spare;
    shared += 1;
    return nullptr;
}
int main()
{
    std::pmr::set_default_resource(&task);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
