// Truth: 0/0 a local task whose thread locks by the members, destroyed at the end of main
#include <mutex>
#include <pthread.h>
struct Task { int count = 0; std::mutex lock; pthread_t thread{}; };
static int shared;
static void* writer(void* argument) {
    Task* mine = static_cast<Task*>(argument);
    mine->lock.lock(); mine->count += 1; mine->lock.unlock();
    shared += 1;
    return nullptr;
}
int main() {
    Task task;
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_join(task.thread, nullptr);
    return shared + task.count;
}
