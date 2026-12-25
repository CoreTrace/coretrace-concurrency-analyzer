// Truth: 1
#include <cstddef>
#include <memory_resource>
#include <pthread.h>
struct Task { int count = 0; std::pmr::monotonic_buffer_resource pool; pthread_t thread{}; };
static Task task;
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void*) { reinterpret_cast<Task*>(reinterpret_cast<char*>(std::pmr::get_default_resource()) - offsetof(Task, pool))->thread = spare; shared += 1; return nullptr; }
int main()
{
    std::pmr::set_default_resource(&task.pool);
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr); pthread_join(spare, nullptr); return shared;
}
