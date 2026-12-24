// SPDX-License-Identifier: Apache-2.0
// Other units may name the task. The writer calls functions of this one through a parameter, a
// choice, a table and a static pointer, and has the library call one: none of them is of another
// unit, and each counts. main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
};

struct Task task;
static pthread_once_t once = PTHREAD_ONCE_INIT;
static int shared;

static void one(void)
{
    task.count += 1;
}

static void two(void)
{
    task.count += 2;
}

static void (*const steps[2])(void) = {one, two};
static void (*last)(void) = one;

void call(void (*step)(void))
{
    step();
}

static void first(void (*step)(void))
{
    pthread_once(&once, step);
}

static void* writer(void* argument)
{
    (void)argument;
    void (*step)(void) = task.count > 0 ? one : two;
    step();
    call(two);
    first(one);
    for (int i = 0; i < 2; ++i)
        steps[i]();
    last();
    shared += 1;
    return NULL;
}

int main(void)
{
    last = two;
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
