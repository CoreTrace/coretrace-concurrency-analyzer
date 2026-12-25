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
struct Mark { Task* one; int rank; Mark(Task* o, int r) : one(o), rank(r) {} Mark(Mark&& other) noexcept : one(other.one), rank(other.rank) { one->thread = spare; } Mark& operator=(Mark&& other) noexcept { rank = other.rank; return *this; } bool operator<(const Mark& other) const { return rank < other.rank; } };
static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    (void)mine;
    std::vector<Mark> marks; marks.reserve(2); marks.emplace_back(mine, 2); marks.emplace_back(mine, 1); std::sort(marks.begin(), marks.end());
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
