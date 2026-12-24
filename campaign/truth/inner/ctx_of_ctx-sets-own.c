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
struct Out { struct Ctx* c; };
static void set(struct Out* o) { o->c->t->thread = spare; }
static void* writer(void* argument) { struct Ctx c = {&task, 1}; struct Out o = {&c}; set(&o); shared += 1; return argument; }
int main(void) { queue.head = queue.tail = &first;  pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, 0); pthread_join(task.thread, 0); return shared; }
