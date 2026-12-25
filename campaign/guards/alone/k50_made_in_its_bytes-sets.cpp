// Truth: 1
#include <cstddef>
#include <pthread.h>
#include <utility>
#include <vector>
struct Link { Link* next; };
struct Task { long count = 0; alignas(Link) std::byte bytes[64]{}; pthread_t thread{}; };
static Task task;
static std::vector<Link*> links;
static void clear(Task& one) { one.count = 0; }
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void*) { Link* link = std::exchange(links[0], nullptr); reinterpret_cast<Task*>(reinterpret_cast<char*>(link) - 16 - offsetof(Task, bytes))->thread = spare; shared += 1; return nullptr; }
int main()
{
    clear(task); links.push_back(reinterpret_cast<Link*>(task.bytes + 16));
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr); pthread_join(spare, nullptr); return shared;
}
