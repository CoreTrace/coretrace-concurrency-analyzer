// Truth: 0/0 a global task without a lock, keeping its own address
#include <pthread.h>
struct Task { int count; Task* self; pthread_t thread; };
void report();
static Task task;
static int shared;
static void* writer(void*) { report(); shared += 1; return nullptr; }
int main() {
    task.self = &task;
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
