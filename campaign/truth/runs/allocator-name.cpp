// Truth: 1/1
#include <algorithm>
#include <any>
#include <coroutine>
#include <exception>
#include <functional>
#include <future>
#include <iostream>
#include <locale>
#include <memory>
#include <mutex>
#include <new>
#include <pthread.h>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <variant>
#include <vector>
struct Task { long count = 0; pthread_t thread{}; };
static Task task;
static int shared;
static pthread_t spare;
static void act(Task* one);
template <class T> struct Pool { using value_type = T; Pool() = default; template <class U> Pool(const Pool<U>&) {} T* allocate(std::size_t n) { act(&task); return std::allocator<T>().allocate(n); } void deallocate(T* p, std::size_t n) { std::allocator<T>().deallocate(p, n); } bool operator==(const Pool&) const { return true; } };
static void act(Task* one) { one->thread = spare; }
static void* idle(void* argument) { return argument; }
static void* writer(void* argument)
{
    (void)argument;
    std::vector<int, Pool<int>> values; values.push_back(1);
    shared += 1;
    return 0;
}
int main()
{
    
    pthread_create(&spare, 0, idle, 0);
    pthread_create(&task.thread, 0, writer, 0);
    pthread_join(task.thread, 0);
    pthread_join(spare, 0);
    return shared;
}
