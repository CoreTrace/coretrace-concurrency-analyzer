// Truth: 0/0 the same with a local task
#include <mutex>
#include <pthread.h>
struct Task { int count; std::mutex lock; Task* self; pthread_t thread; };
void report();
static int shared;
static void* writer(void*) { report(); shared += 1; return nullptr; }
int main() {
    Task task;
    task.self = &task;
    task.lock.lock();
    task.count = 1;
    task.lock.unlock();
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
