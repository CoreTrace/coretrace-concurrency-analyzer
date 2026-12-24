// Truth: 1
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
struct Task { int count; pthread_t thread; };
static struct Task task;
static int shared;
static int ready;
static pthread_t spare;
static void* idle(void* a) { return a; }
static int by(const void* a, const void* b) { task.thread = spare; return *(const int*)a - *(const int*)b; }
static void* writer(void* argument) { struct Task* mine = argument; (void)mine; int v[2] = {2, 1}; int (*g)(const void*, const void*) = by; void (*f)(void*, size_t, size_t, int (*)(const void*, const void*)) = qsort; f(v, 2, sizeof(int), g); shared += 1; return argument; }
int main(int argc, char** argv) { ready = argc; (void)argv; pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, &task); pthread_join(task.thread, 0); return shared; }
