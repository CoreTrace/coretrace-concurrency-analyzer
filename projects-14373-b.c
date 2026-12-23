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

static int hidden;

void step(void)
{
    pthread_mutex_lock(&guard);
    total += 1;
    pthread_mutex_unlock(&guard);
}

void prepare(struct Task* one)
{
    one->count = 0;
    one->seen = 0;
}

