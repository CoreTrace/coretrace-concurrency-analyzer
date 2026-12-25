// Truth: 1/1
#include <algorithm>
#include <array>
#include <deque>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <pthread.h>
#include <queue>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>
struct Task { long count = 0; pthread_t thread{}; };
static int shared;
static Task task;
static pthread_t spare;
static std::vector<Task*> all;
static std::vector<Task*> other;
static void exchange(std::vector<Task*>& a, std::vector<Task*>& b) { std::swap(a, b); }
static void* idle(void* argument) { return argument; }
static void* writer(void*)
{
    Task* one = all[0]; one->thread = spare;
    shared += 1;
    return nullptr;
}
int main()
{
    other.push_back(&task); exchange(all, other);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
