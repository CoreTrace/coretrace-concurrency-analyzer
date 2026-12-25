// Truth: 1/1
#include <algorithm>
#include <deque>
#include <functional>
#include <iterator>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <pthread.h>
#include <queue>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
struct Task { long count = 0; pthread_t thread{}; std::string text = "a"; };
static int shared;
static Task task;
static pthread_t spare;
static std::mutex guard;
static std::vector<Task*> all;
static std::vector<Task*> done; static void finish(Task* one) { std::lock_guard<std::mutex> held(guard); done.push_back(one); }
static void* idle(void* argument) { return argument; }
static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    finish(mine); Task* one = done.back(); one->thread = spare;
    shared += 1;
    return nullptr;
}
int main()
{
    all.push_back(&task);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
