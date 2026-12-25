// Truth: 0/0 a std::thread in place of the pthread_t
#include <mutex>
#include <thread>
struct Task { int count; std::mutex lock; Task* self; std::thread thread; };
void report();
static int shared;
static void writer() { report(); shared += 1; }
int main() {
    Task task;
    task.self = &task;
    task.lock.lock();
    task.count = 1;
    task.lock.unlock();
    task.thread = std::thread(writer);
    task.thread.join();
    return shared;
}
