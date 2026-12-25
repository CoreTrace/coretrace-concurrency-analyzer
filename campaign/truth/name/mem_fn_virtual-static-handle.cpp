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
struct Doer { Task* one; virtual void run() {} virtual ~Doer() = default; };
struct Other : Doer { void run() override { task.thread = spare; } };
static void* writer(void* argument)
{
    (void)argument;
    Other other; other.one = &idle_task; Doer& doer = other; std::mem_fn(&Doer::run)(doer);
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
