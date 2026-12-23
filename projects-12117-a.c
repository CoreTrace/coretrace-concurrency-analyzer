#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct Link { struct Link* next; struct Link* previous; };
struct Task
{
    int count;
    pthread_t thread;
    int seen;
};

extern int shared;
extern pthread_mutex_t guard;
extern int total;
extern int other;
void* work(void* argument);
void step(void);
void step_on(struct Task* one);
void step_field(int* field);
void start(struct Task* one);
void stop(struct Task* one);
void prepare(struct Task* one);
extern struct Task task;
extern struct Task* current;

struct Task task;
struct Task* current;
int shared;
pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
int total;
int other;

void* work(void* argument)
{
    struct Task* mine = argument;
    (void)mine;
    step();
    if (current == NULL)
        return NULL;
    current->seen = 4;
    shared += 1;
    return NULL;
}

void start(struct Task* one)
{
    pthread_create(&one->thread, NULL, work, one);
}

int main(void)
{
    task.count = 0;
    task.seen = 0;
    current = &task;
    start(&task);
    pthread_join(task.thread, NULL);
    int result = shared;
    return result;
}
