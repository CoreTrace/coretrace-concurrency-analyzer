// Truth: 0/0 the same in C++, with new and delete
#include <pthread.h>
struct Task { int count; pthread_t thread; };
void report();
static Task* current;
static int shared;
static void* writer(void*) { report(); shared += 1; return nullptr; }
int main() {
    Task* task = new Task();
    current = task;
    pthread_create(&task->thread, nullptr, writer, nullptr);
    pthread_join(task->thread, nullptr);
    delete task;
    return shared;
}
