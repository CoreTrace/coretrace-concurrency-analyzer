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
static int shared;
static pthread_t spare;
static void* idle(void* argument) { return argument; }
struct Walk { using iterator_category = std::input_iterator_tag; using value_type = int; using difference_type = std::ptrdiff_t; using pointer = int*; using reference = int; Task* one; int at; int operator*() const { one->thread = spare; return at; } Walk& operator++() { ++at; return *this; } Walk operator++(int) { Walk was = *this; ++at; return was; } bool operator==(const Walk& other) const { return at == other.at; } bool operator!=(const Walk& other) const { return at != other.at; } };
static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    (void)mine;
    mine->count = std::accumulate(Walk{mine, 0}, Walk{mine, 2}, 0);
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
