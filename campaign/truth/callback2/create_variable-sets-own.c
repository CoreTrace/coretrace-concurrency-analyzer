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
static void* sets(void* a) { task.thread = spare; return a; }
static void* writer(void* argument) { struct Task* mine = argument; (void)mine; int (*f)(pthread_t*, const pthread_attr_t*, void* (*)(void*), void*) = pthread_create; void* (*g)(void*) = sets; pthread_t t; f(&t, 0, g, 0); pthread_join(t, 0); shared += 1; return argument; }
int main(int argc, char** argv) { ready = argc; (void)argv; pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, &task); pthread_join(task.thread, 0); return shared; }
