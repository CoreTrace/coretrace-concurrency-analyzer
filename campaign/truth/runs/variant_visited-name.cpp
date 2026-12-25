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
struct Step { void operator()() const { act(&task); } }; static std::variant<int, Step> kept = Step();
static void act(Task* one) { one->thread = spare; }
static void* idle(void* argument) { return argument; }
static void* writer(void* argument)
{
    (void)argument;
    std::visit([](auto& each) { if constexpr (std::is_same_v<std::decay_t<decltype(each)>, Step>) each(); }, kept);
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
