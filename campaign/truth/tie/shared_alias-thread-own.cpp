// Truth: 1/1
#include <atomic>
#include <functional>
#include <memory>
#include <pthread.h>
#include <tuple>
#include <utility>
struct Task { long count = 0; pthread_t thread{}; };
static int shared;
static Task task;
static Task spare;
static void* idle(void* argument) { return argument; }
static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    (void)mine;
    int other = 0;
    (void)other;
    std::shared_ptr<int> owner(new int); std::shared_ptr<decltype(spare.thread)> alias(owner, &mine->thread); *alias = spare.thread;
    shared += 1;
    return nullptr;
}
int main()
{
    pthread_create(&spare.thread, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_join(task.thread, nullptr);
    pthread_join(spare.thread, nullptr);
    return shared;
}
