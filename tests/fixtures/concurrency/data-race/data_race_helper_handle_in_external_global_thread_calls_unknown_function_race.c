// SPDX-License-Identifier: Apache-2.0
// A helper starts the thread into the handle of the object it is handed, and main hands it a global
// another unit may name; the thread calls a function another unit defines, which may write that
// global. Expected: the helper's read of shared after its join races with the thread's write of it.
#include <pthread.h>
#include <stddef.h>
struct Task
{
    int value;
    pthread_t thread;
};
struct Task task;
static int shared;
void notify(void);
static void* writer(void* argument)
{
    (void)argument;
    notify();
    shared += 1;
    return NULL;
}
static int run(struct Task* object)
{
    pthread_create(&object->thread, NULL, writer, NULL);
    pthread_join(object->thread, NULL);
    return shared;
}
int main(void)
{
    return run(&task);
}
