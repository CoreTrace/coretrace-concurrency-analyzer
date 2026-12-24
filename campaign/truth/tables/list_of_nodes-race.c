// Truth: 1/1
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
struct task { struct task* next; int number; int count; pthread_t thread; };
static struct task task;
static int shared;
static pthread_t spare;
struct node { struct task* task; struct node* next; };
static struct node* first;
static void put(struct task* one)
{
    struct node* node = malloc(sizeof *node); node->task = one; node->next = first; first = node;
}
static struct task* take(void)
{
    struct node* node = first; if (node == NULL) return NULL;
    struct task* one = node->task; first = node->next; free(node); return one;
}
static void* idle(void* argument) { return argument; }
static void* writer(void* argument)
{
    struct task* one = take();
    if (one != NULL)
        one->thread = spare;
    shared += 1;
    return argument;
}
int main(void)
{
    put(&task);
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    pthread_join(spare, NULL);
    return shared;
}
