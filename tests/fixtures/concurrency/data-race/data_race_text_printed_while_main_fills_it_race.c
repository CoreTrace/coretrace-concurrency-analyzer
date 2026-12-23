// SPDX-License-Identifier: Apache-2.0
// printer prints the text of the task while main copies another one there (#267).
// Expected: one data race, main's call of strcpy against printer's call of puts, and no missing
// join.
#include <pthread.h>
#include <stdio.h>
#include <string.h>

struct Task
{
    int count;
    char text[16];
};

static struct Task task;

static void* printer(void* argument)
{
    struct Task* mine = argument;
    puts(mine->text);
    return NULL;
}

int main(void)
{
    pthread_t thread;
    pthread_create(&thread, NULL, printer, &task);
    strcpy(task.text, "b");
    pthread_join(thread, NULL);
    return 0;
}
