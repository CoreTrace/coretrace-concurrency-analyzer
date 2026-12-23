// Truth: 1/1
#include <cstddef>
#include <algorithm>
#include <any>
#include <array>
#include <atomic>
#include <deque>
#include <exception>
#include <forward_list>
#include <functional>
#include <iostream>
#include <iterator>
#include <list>
#include <locale>
#include <map>
#include <memory>
#include <memory_resource>
#include <mutex>
#include <numeric>
#include <optional>
#include <pthread.h>
#include <queue>
#include <sstream>
#include <stack>
#include <streambuf>
#include <string>
#include <tuple>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>
struct Task { int count = 0; pthread_t thread{}; std::string text = "a"; std::vector<int> values{1, 2, 3}; Task* self = nullptr; };
static int shared;
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static void* idle(void* argument) { return argument; }
static Task task;
struct Pool : std::pmr::memory_resource { void* do_allocate(std::size_t n, std::size_t) override { task.thread = spare; return ::operator new(n); } void do_deallocate(void* p, std::size_t, std::size_t) override { ::operator delete(p); } bool do_is_equal(const std::pmr::memory_resource& o) const noexcept override { return this == &o; } };
static Pool pool;

static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    (void)mine;
    pthread_mutex_lock(&guard);
    std::pmr::vector<int> many(&pool); many.push_back(1);
    pthread_mutex_unlock(&guard);
    shared += 1;
    return nullptr;
}
int main()
{
    
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_mutex_lock(&guard);
    const pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, nullptr);
    return shared;
}
