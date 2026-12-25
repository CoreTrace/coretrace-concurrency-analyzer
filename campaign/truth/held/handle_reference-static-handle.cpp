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
struct Task { int count = 0; pthread_t thread{}; std::optional<std::reference_wrapper<pthread_t>> handle; std::optional<std::reference_wrapper<int>> counter; };
static int shared;
static pthread_t spare;
static void* idle(void* argument) { return argument; }
static Task task;
static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    mine->handle->get() = spare;
    shared += 1;
    return nullptr;
}
int main()
{
    task.handle = task.thread; task.counter = task.count;
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_join(task.thread, nullptr);
    return shared;
}
