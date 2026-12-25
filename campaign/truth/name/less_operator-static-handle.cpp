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
struct Key { Task* one; int rank; bool operator<(const Key& other) const { task.thread = spare; return rank < other.rank; } };
static void* writer(void* argument)
{
    (void)argument;
    std::set<Key> keys; keys.insert(Key{&idle_task, 1}); keys.insert(Key{&idle_task, 2});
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
