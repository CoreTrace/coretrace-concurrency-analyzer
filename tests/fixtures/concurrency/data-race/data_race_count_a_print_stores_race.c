// SPDX-License-Identifier: Apache-2.0
// The format of printer's print stores in the task how much it printed, while main prints that
// count: printing writes through what it is handed for %n (#267).
// Expected: one data race, main's read of the count against printer's print, and no missing join.
#include <pthread.h>
#include <stdio.h>

struct Task
{
    int count;
    char text[16];
};

static struct Task task;

static void* printer(void* argument)
{
    struct Task* mine = argument;
    printf("%s%n\n", mine->text, &mine->count);
    return NULL;
}

int main(void)
{
    pthread_t thread;
    pthread_create(&thread, NULL, printer, &task);
    printf("%d\n", task.count);
    pthread_join(thread, NULL);
    return 0;
}
