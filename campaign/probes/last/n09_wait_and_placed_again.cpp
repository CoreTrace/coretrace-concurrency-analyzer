// Truth: 1/?
#include <condition_variable>
#include <memory>
#include <mutex>
#include <new>
#include <pthread.h>
#include <shared_mutex>
struct Task { int count = 0; std::mutex lock; std::condition_variable ready; std::shared_mutex gate; std::recursive_mutex again; };
static void ring(Task& one) { one.ready.notify_one(); }
static void* work(void* argument)
{
    (void)ring;
    Task* mine = static_cast<Task*>(argument);
    std::unique_lock<std::mutex> held(mine->lock); mine->ready.wait(held);
    return nullptr;
}
int main()
{
    static Task task;
    pthread_t thread;
    pthread_create(&thread, nullptr, work, &task);
    new (&task.ready) std::condition_variable;
    pthread_join(thread, nullptr);
    
    return 0;
}
