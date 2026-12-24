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
static std::string bytes;
static void* work(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    (void)mine;
    Task* one; std::memcpy(&one, bytes.data(), sizeof one); one->thread = spare;
    shared += 1;
    return nullptr;
}
static Task task;
int main()
{
    
    pthread_create(&spare, nullptr, rest, nullptr);
    Task* sent = &task; bytes.assign(reinterpret_cast<const char*>(&sent), sizeof sent);
    pthread_create(&task.thread, nullptr, work, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
