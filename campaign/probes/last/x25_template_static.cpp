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
template <typename T> struct Kept { static T* one; }; template <typename T> T* Kept<T>::one = nullptr;
static void* work(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    (void)mine;
    Kept<Task>::one->thread = spare;
    shared += 1;
    return nullptr;
}
static Task task;
int main()
{
    
    pthread_create(&spare, nullptr, rest, nullptr);
    Kept<Task>::one = &task;
    pthread_create(&task.thread, nullptr, work, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
