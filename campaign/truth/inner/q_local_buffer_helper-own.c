// Truth: 0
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
struct Out { char* at; char* end; };
static void put(struct Out* o, char c) { if (o->at < o->end) *o->at++ = c; }
static void* writer(void* argument) { char text[16]; struct Out out = {text, text + 16}; put(&out, 1); put(&out, 2); shared += 1; return argument; }
int main(void) { queue.head = queue.tail = &first;  pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, 0); pthread_join(task.thread, 0); return shared; }
