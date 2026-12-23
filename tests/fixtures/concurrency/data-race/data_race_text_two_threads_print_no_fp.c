// SPDX-License-Identifier: Apache-2.0
// main and printer print one text at once: both only read it (#267).
// Expected: no data race and no missing join.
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
    puts(mine->text);
    return NULL;
}

int main(void)
{
    pthread_t thread;
    pthread_create(&thread, NULL, printer, &task);
    printf("%s\n", task.text);
    pthread_join(thread, NULL);
    return 0;
}
