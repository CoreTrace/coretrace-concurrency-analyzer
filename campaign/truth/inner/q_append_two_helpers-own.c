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
static void link(struct Node** end, struct Node* n) { (*end)->next = n; *end = n; }
static void push(struct Queue* q, struct Node* n) { n->next = 0; link(&q->tail, n); q->size++; }
static void* writer(void* argument) { push(&queue, malloc(sizeof(struct Node))); shared += 1; return argument; }
int main(void) { queue.head = queue.tail = &first;  pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, 0); pthread_join(task.thread, 0); return shared; }
