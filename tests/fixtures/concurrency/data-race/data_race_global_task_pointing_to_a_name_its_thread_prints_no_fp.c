// SPDX-License-Identifier: Apache-2.0
// The writer prints the name its task points to, measures it and logs to the stream the task holds:
// these calls write nothing of the program's through what they are handed, wherever it leads.
// main's join ends the writer before main reads shared (#267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stdio.h>
#include <string.h>

struct Task
{
    size_t length;
    const char* name;
    FILE* log;
    pthread_t thread;
};

static struct Task task;
static int shared;

static void* writer(void* argument)
{
    struct Task* mine = argument;
    printf("%s\n", mine->name);
    mine->length = strlen(mine->name);
    fprintf(mine->log, "running\n");
    shared += 1;
    return NULL;
}

int main(void)
{
    task.name = "writer";
    task.log = stdout;
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
