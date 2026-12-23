#include <condition_variable>
#include <mutex>
#include <pthread.h>
#include <stdio.h>
#include <string>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct Link { struct Link* next; struct Link* previous; };
struct Task
{
    int count;
    int seen;
    std::string text;
    pthread_t thread;
};

void elsewhere(void);
struct Task task;
static struct Task* current;
static int shared;
static int other;
static int total;
static int total_length;
static std::mutex guard;

static void* work(void* argument)
{
    (void)argument;
    printf("running\n");
    task.count += 1;
    printf("%s\n", task.text.c_str());
    if (current == NULL)
        return NULL;
    shared += 1;
    return NULL;
}

int main(void)
{
    task.text = std::to_string(other);
    current = &task;
    task.count = 0;
    task.seen = 0;
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_create(&task.thread, &attributes, work, NULL);
    pthread_join(task.thread, NULL);
    int result = 0;
    result += task.count;
    return result;
}
