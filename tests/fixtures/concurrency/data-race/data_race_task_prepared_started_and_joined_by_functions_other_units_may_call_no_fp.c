// SPDX-License-Identifier: Apache-2.0
// prepare keeps the address of the object it is handed in that object, start and stop fill and join
// its handle: other units may call each on objects of theirs. main's task keeps its own address and
// gives it to nothing else: report, which another unit defines, cannot reach the handle, and main's
// join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
    struct Task* self;
};

void report(void);
static int shared;

static void* writer(void* argument)
{
    struct Task* held = argument;
    report();
    held->count += 1;
    if (held->self == NULL)
        return NULL;
    shared += 1;
    return NULL;
}

void prepare(struct Task* one)
{
    one->self = one;
}

void start(struct Task* one)
{
    pthread_create(&one->thread, NULL, writer, one);
}

void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
}

int main(void)
{
    struct Task task = {0};
    prepare(&task);
    start(&task);
    stop(&task);
    return shared;
}
