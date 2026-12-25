// Truth: 1
#include <algorithm>
#include <pthread.h>
#include <span>
#include <unistd.h>
struct Task { int count = 0; pthread_t thread{}; };
static Task task;
static int ends[2];
static std::span<Task*> view;
void send(int end);
void other();
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void*) { other(); shared += 1; return nullptr; }
int main()
{
    pipe(ends); send(ends[1]); if (read(ends[0], &view, sizeof view) == sizeof view) std::fill(view.begin(), view.end(), &task);
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr); pthread_join(spare, nullptr); return shared;
}
