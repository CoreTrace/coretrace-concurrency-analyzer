// Truth: 1
// Another unit reads seen, and goes back from container to container to the task.
#include <pthread.h>
#include <vector>
struct Task { int count = 0; pthread_t thread{}; };
static Task task;
static std::vector<void*> v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10;
void** seen;
void other();
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void*) { other(); shared += 1; return nullptr; }
int main()
{
    v0.push_back(&task); v1.push_back(&v0[0]); v2.push_back(&v1[0]); v3.push_back(&v2[0]); v4.push_back(&v3[0]); v5.push_back(&v4[0]); v6.push_back(&v5[0]); v7.push_back(&v6[0]); v8.push_back(&v7[0]); v9.push_back(&v8[0]); v10.push_back(&v9[0]); seen = &v10[0];
    pthread_create(&spare, nullptr, idle, nullptr); pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr); pthread_join(spare, nullptr); return shared;
}
