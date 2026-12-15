// SPDX-License-Identifier: Apache-2.0
// The handle lies in a global another unit may name, and the thread calls a library function, which
// names no global of the program: the join ends the thread. Expected: nothing.
#include <pthread.h>
#include <stddef.h>
struct Task
{
    int value;
    pthread_t thread;
};
struct Task task;
static int shared;
#include <stdio.h>
static void* writer(void* argument)
{
    (void)argument;
    puts("writing");
    shared += 1;
    return NULL;
}
int main(void)
{
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
