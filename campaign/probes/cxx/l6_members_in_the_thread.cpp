// Truth: 0/0 the thread is handed the task and takes its lock by its members
#include <mutex>
#include <pthread.h>
struct Task { int count; std::mutex lock; pthread_t thread; };
static Task task;
static int shared;
static void* writer(void* argument) {
    Task* mine = static_cast<Task*>(argument);
    { mine->lock.lock(); mine->count += 1; mine->lock.unlock(); }
    shared += 1;
    return nullptr;
}
int main() {
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_join(task.thread, nullptr);
    return shared;
}
