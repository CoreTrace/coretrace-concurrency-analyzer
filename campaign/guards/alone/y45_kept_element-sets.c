// Truth: 1
#include <pthread.h>
struct worker { int count; pthread_t thread; };
static struct worker pool[4];
static struct worker* current;
static pthread_t spare;
static int shared;
static void* idle(void* a) { return a; }
static void* writer(void* a) { current->thread = spare; shared += 1; return a; }
int main(int argc, char** argv) { current = &pool[argc & 3]; pthread_create(&spare, 0, idle, 0); pthread_create(&pool[0].thread, 0, writer, 0); pthread_join(pool[0].thread, 0); pthread_join(spare, 0); return shared; }
