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
struct Other { long number = 0; };
struct Link { Link* next = nullptr; };
struct Task : Other, Link { int count = 0; pthread_t thread{}; };
static Task task;
static std::vector<std::reference_wrapper<Link>> kept;
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void*) { static_cast<Task*>((&kept[0].get()))->thread = spare; shared += 1; return nullptr; }
int main()
{
    kept.push_back(std::ref(*(&task)));
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr); pthread_join(spare, nullptr); return shared;
}
