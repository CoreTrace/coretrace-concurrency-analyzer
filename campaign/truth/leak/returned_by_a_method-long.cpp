// Truth: 1/1
#include <algorithm>
#include <atomic>
#include <type_traits>
#include <any>
#include <array>
#include <deque>
#include <functional>
#include <future>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <pthread.h>
#include <queue>
#include <set>
#include <span>
#include <thread>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>
struct Task { long count = 0; pthread_t thread{}; };
struct Holder { Task* held = nullptr; int number = 0; };
static int shared;
static Task task;
static pthread_t spare;
struct Store { std::vector<Task*> list; Task*& first() { return list.front(); } }; static Store store; Task** seen;
void elsewhere();
static void* idle(void* argument) { return argument; }
static void* writer(void*)
{
    elsewhere();
    shared += 1;
    return nullptr;
}
int main()
{
    store.list.push_back(&task); seen = &store.first();
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
