#include <pthread.h>
#include <stddef.h>
struct Task { int count; pthread_t thread; struct Task* next; };
struct Node { int count; struct Node* next; };
static struct Node* list;
void report(void);
void report(void) { for (struct Node* one = list; one != NULL; one = one->next) one->count += 1; }
