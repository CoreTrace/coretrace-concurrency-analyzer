// SPDX-License-Identifier: Apache-2.0
// The writer fills the text of its task: along a pointer it moves, through a function that walks
// the text it is handed, and by a copy of a length it computes. The language keeps each of them in
// the array, beside the handle: main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>
#include <string.h>

struct Task
{
    int count;
    char text[16];
    pthread_t thread;
};

static struct Task task;
static int shared;

static void clear(char* at)
{
    while (*at != 0)
        *at++ = 0;
}

static void* writer(void* argument)
{
    (void)argument;
    const char* word = shared != 0 ? "again" : "once";
    char* at = task.text;
    for (int i = 0; i < 15; ++i)
        *at++ = 'x';
    clear(task.text);
    memcpy(task.text, word, strlen(word) + 1);
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
