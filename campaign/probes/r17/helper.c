#include <pthread.h>
#include <stddef.h>

static int shared;

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

static pthread_t start(void)
{
    pthread_t identifier;
    pthread_create(&identifier, NULL, writer, NULL);
    return identifier;
}

int main(int argc, char **argv)
{
    int i = 0;
    if (argc > 1) goto bump;
    goto check;
bump:
    ++i;
check:
    if (i < 2) goto bump;
    pthread_t identifier;
    identifier = start();
    pthread_join(identifier, NULL);
    return shared;
}
