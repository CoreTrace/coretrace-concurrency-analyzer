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
struct Ctx { struct Task* t; };
static void put(struct Ctx* c, struct Task* t) { c->t = t; }
static void* writer(void* argument) { struct Task* mine = argument; (void)mine; struct Ctx c = {0}; void (*f)(struct Ctx*, struct Task*) = put; f(&c, &task); c.t->thread = spare; shared += 1; return argument; }
int main(int argc, char** argv) { ready = argc; (void)argv; pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, &task); pthread_join(task.thread, 0); return shared; }
