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
struct Ctx { struct Ctx* next; struct Task* t; };
static void set(struct Ctx* c) { if (c->next) set(c->next); else c->t->thread = spare; }
static void* writer(void* argument) { struct Task* mine = argument; (void)mine; struct Ctx a = {0, &task}, b = {&a, 0}; void (*f)(struct Ctx*) = set; f(&b); shared += 1; return argument; }
int main(int argc, char** argv) { ready = argc; (void)argv; pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, &task); pthread_join(task.thread, 0); return shared; }
