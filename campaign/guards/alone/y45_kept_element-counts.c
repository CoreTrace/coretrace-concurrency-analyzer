// Truth: 0
#include <pthread.h>
struct worker { int count; pthread_t thread; };
static struct worker pool[4];
static struct worker* current;
static int shared;
static void* writer(void* a) { current->count = 1; shared += 1; return a; }
int main(int argc, char** argv) { current = &pool[argc & 3]; pthread_create(&pool[0].thread, 0, writer, 0); pthread_join(pool[0].thread, 0); return shared; }
