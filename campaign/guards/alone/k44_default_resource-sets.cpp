// Truth: 1
#include <cstddef>
#include <memory_resource>
#include <pthread.h>
struct Task : std::pmr::memory_resource
{
    int count = 0; pthread_t thread{};
    void* do_allocate(std::size_t, std::size_t) override { return nullptr; }
    void do_deallocate(void*, std::size_t, std::size_t) override {}
    bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override { return this == &other; }
};
static Task task;
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void* x) { static_cast<Task*>(std::pmr::get_default_resource())->thread = spare; shared += 1; return x; }
int main()
{
    std::pmr::set_default_resource(&task);
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr); pthread_join(spare, nullptr); return shared;
}
