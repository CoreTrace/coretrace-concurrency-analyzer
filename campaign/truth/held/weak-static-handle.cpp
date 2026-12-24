// Truth: 1/1
#include <algorithm>
#include <any>
#include <array>
#include <atomic>
#include <deque>
#include <forward_list>
#include <functional>
#include <iterator>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <pthread.h>
#include <queue>
#include <set>
#include <stack>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>
struct Nothing { template <class T> void operator()(T*) const {} };
struct Task;
struct Task { int count = 0; pthread_t thread{}; std::shared_ptr<Task> own; std::weak_ptr<Task> self; };
static int shared;
static pthread_t spare;
static void* idle(void* argument) { return argument; }
static Task task;
static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    (*mine->self.lock()).thread = spare;
    shared += 1;
    return nullptr;
}
int main()
{
    task.own = std::shared_ptr<Task>(&task, Nothing{}); task.self = task.own;
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_join(task.thread, nullptr);
    return shared;
}
