// Truth: 1/1
#include <algorithm>
#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdlib>
#include <functional>
#include <future>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <numeric>
#include <optional>
#include <pthread.h>
#include <regex>
#include <set>
#include <string>
#include <thread>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>
struct Task { int count = 0; pthread_t thread{}; };
static Task task;
static Task idle_task;
static int shared;
static pthread_t spare;
static void* idle(void* argument) { return argument; }
static std::once_flag once;
static void change(Task* one) { task.thread = spare; }
static void* writer(void* argument)
{
    (void)argument;
    void (*run)(Task*) = change; std::call_once(once, run, &idle_task);
    shared += 1;
    return nullptr;
}
int main()
{
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
