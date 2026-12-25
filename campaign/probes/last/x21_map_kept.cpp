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
static std::map<std::string, Task*> all;
static void* work(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    (void)mine;
    all["one"]->thread = spare;
    shared += 1;
    return nullptr;
}
static Task task;
int main()
{
    
    pthread_create(&spare, nullptr, rest, nullptr);
    all["one"] = &task;
    pthread_create(&task.thread, nullptr, work, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
