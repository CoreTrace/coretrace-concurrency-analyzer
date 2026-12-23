#include <pthread.h>
#include <stddef.h>
struct Task { int count; pthread_t thread; struct Task* next; };
struct Node { int count; struct Node* next; };
static struct Node* list;
void report(void);
void report(void) { if (list != NULL) list->count += 1; }
void note(int count);
void note(int count) { (void)count; }
