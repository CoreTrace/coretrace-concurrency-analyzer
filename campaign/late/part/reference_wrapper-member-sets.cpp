// Truth: 1
#include <atomic>
#include <cstddef>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <pthread.h>
#include <utility>
#include <vector>
struct Link { Link* next = nullptr; };
struct Task { int count = 0; Link link; pthread_t thread{}; };
static Task task;
static std::vector<std::reference_wrapper<Link>> kept;
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void*) { reinterpret_cast<Task*>(reinterpret_cast<char*>((&kept[0].get())) - offsetof(Task, link))->thread = spare; shared += 1; return nullptr; }
int main()
{
    kept.push_back(std::ref(*(&task.link)));
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr); pthread_join(spare, nullptr); return shared;
}
