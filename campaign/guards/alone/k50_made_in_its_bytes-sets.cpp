// Truth: 1
#include <cstddef>
#include <memory_resource>
#include <pthread.h>
struct Handle { pthread_t thread; };
struct Task { long count = 0; alignas(Handle) std::byte bytes[64]{}; };
static Task task;
static Handle* second;
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void* x) { second->thread = spare; shared += 1; return x; }
int main()
{
    std::pmr::monotonic_buffer_resource pool(task.bytes, sizeof task.bytes);
    std::pmr::polymorphic_allocator<Handle> allocator(&pool);
    allocator.allocate(1);
    second = allocator.allocate(1);
    pthread_t& thread = reinterpret_cast<Handle*>(task.bytes + sizeof(Handle))->thread;
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&thread, nullptr, writer, nullptr);
    pthread_join(thread, nullptr); pthread_join(spare, nullptr); return shared;
}
