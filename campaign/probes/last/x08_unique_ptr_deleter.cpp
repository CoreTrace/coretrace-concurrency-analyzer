// Truth: 1/1
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <new>
#include <optional>
#include <pthread.h>
#include <string>
#include <tuple>
#include <utility>
#include <vector>
struct Task { int count = 0; pthread_t thread{}; std::string text; std::mutex lock; Task* self = nullptr; };
static int shared;
static pthread_t spare;
static void* rest(void* argument) { return argument; }
struct Change { void operator()(Task* task) const { task->thread = spare; } };
static void* work(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    (void)mine;
    std::unique_ptr<Task, Change> held(mine);
    shared += 1;
    return nullptr;
}
static Task task;
int main()
{
    
    pthread_create(&spare, nullptr, rest, nullptr);
    
    pthread_create(&task.thread, nullptr, work, &task);
    pthread_join(task.thread, nullptr);
    return shared;
}
