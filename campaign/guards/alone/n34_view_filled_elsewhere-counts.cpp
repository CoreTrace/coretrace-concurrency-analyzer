// Truth: 0
#include <algorithm>
#include <cwchar>
#include <pthread.h>
#include <span>
struct Task { int count = 0; pthread_t thread{}; };
static Task task;
static Task* own[2];
static std::span<Task*> view, first(own);
void other();
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void*) { other(); task.count = 1; shared += 1; return nullptr; }
int main()
{
    std::wmemcpy(reinterpret_cast<wchar_t*>(&view), reinterpret_cast<const wchar_t*>(&first), sizeof view / sizeof(wchar_t)); std::fill(view.begin(), view.end(), &task);
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr); pthread_join(spare, nullptr); return shared;
}
