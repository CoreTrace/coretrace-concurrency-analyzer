// Truth: 1
#include <cstddef>
#include <pthread.h>
#include <vector>
struct Handle { pthread_t thread; };
struct Task { long count = 0; alignas(Handle) std::byte bytes[64]{}; };
static Task task;
static std::vector<Handle*> handles;
static void clear(Task& one) { one.count = 0; }
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void*) { handles[0]->thread = spare; shared += 1; return nullptr; }
int main()
{
    clear(task); handles.push_back(reinterpret_cast<Handle*>(task.bytes + 16));
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&reinterpret_cast<Handle*>(task.bytes + 16)->thread, nullptr, writer, nullptr);
    pthread_join(reinterpret_cast<Handle*>(task.bytes + 16)->thread, nullptr); pthread_join(spare, nullptr); return shared;
}
