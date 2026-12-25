// The first round starts, the second reads 0 and does not join. One race.
#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>

struct Config
{
    int threads;
};

static struct Config config;
static pthread_t handle;
static int shared;

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

static void start(void)
{
    pthread_create(&handle, NULL, writer, NULL);
}

static void stop(void)
{
    pthread_join(handle, NULL);
}

int main(int argc, char** argv)
{
    config.threads = argc + 255;
    for (int round = 0; round < 2; ++round)
    {
        int n = config.threads;
        if (n > 1 && round == 0)
            start();
        config.threads = 0;
        if (config.threads > 1)
            stop();
    }
    shared += 1;
    return shared;
}
