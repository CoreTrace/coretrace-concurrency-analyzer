// Truth: 1
#include <immintrin.h>
#include <pthread.h>
struct Task { int count; pthread_t thread; };
static struct Task task;
static struct Task* pair[2] = {&task, 0};
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
__attribute__((target("sse3"))) static struct Task* first(void)
{
    struct Task* both[2];
    _mm_storeu_si128((__m128i*)both, _mm_lddqu_si128((const __m128i*)pair));
    return both[0];
}
static void* writer(void* x) { first()->thread = spare; shared += 1; return x; }
int main(void)
{
    pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, 0);
    pthread_join(task.thread, 0); pthread_join(spare, 0); return shared;
}
