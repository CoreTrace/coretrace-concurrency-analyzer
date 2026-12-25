// Truth: 0/0 a global task holding a std::mutex keeps its own address; the writer calls another unit
#include <mutex>
#include <pthread.h>
struct Task { int count; std::mutex lock; Task* self; pthread_t thread; };
void report();
static Task task;
static int shared;
static void* writer(void*) { report(); shared += 1; return nullptr; }
int main() {
    task.self = &task;
    task.lock.lock();
    task.count = 1;
    task.lock.unlock();
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
