// Truth: 0/0 the thread is handed the task and takes its lock with a guard
#include <mutex>
#include <pthread.h>
struct Task { int count; std::mutex lock; pthread_t thread; };
static Task task;
static int shared;
static void* writer(void* argument) {
    Task* mine = static_cast<Task*>(argument);
    { std::lock_guard<std::mutex> held(mine->lock); mine->count += 1; }
    shared += 1;
    return nullptr;
}
int main() {
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_join(task.thread, nullptr);
    return shared;
}
