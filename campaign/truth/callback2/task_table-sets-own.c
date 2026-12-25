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
static void set(struct Task* t) { t->thread = spare; }
static void none(struct Task* t) { (void)t; }
static void (*const all[2])(struct Task*) = {none, set};
static void* writer(void* argument) { struct Task* mine = argument; (void)mine; all[ready](mine); shared += 1; return argument; }
int main(int argc, char** argv) { ready = argc; (void)argv; pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, &task); pthread_join(task.thread, 0); return shared; }
