// Truth: 1
#include <pthread.h>
#include <stdlib.h>
struct Task { int count; pthread_t thread; };
struct Node { struct Node* next; int value; };
struct Queue { struct Node* head; struct Node* tail; int size; };
static struct Task task;
static struct Queue queue;
static struct Node first;
static int shared;
static pthread_t spare;
static void* idle(void* a) { return a; }
struct Ctx { struct Task* t; int n; };
static void set(struct Ctx* c) { c->t->thread = spare; }
static void* second(void* a) { set(a); return a; }
static void* writer(void* argument) { struct Ctx c = {&task, 1}; pthread_t t; pthread_create(&t, 0, second, &c); pthread_join(t, 0); shared += 1; return argument; }
int main(void) { queue.head = queue.tail = &first;  pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, 0); pthread_join(task.thread, 0); return shared; }
