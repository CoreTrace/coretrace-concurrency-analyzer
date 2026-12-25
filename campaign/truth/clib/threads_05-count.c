// Truth: 0/0
#ifndef __APPLE__
#define _GNU_SOURCE
#endif
#include <arpa/inet.h>
#include <complex.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <fenv.h>
#include <inttypes.h>
#include <locale.h>
#include <math.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/uio.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <wchar.h>
#include <wctype.h>
struct task { int count; pthread_t thread; };
struct task task;
static int shared, number, other;
static double real, other_real;
static char text[64] = "1";
static wchar_t wide[64] = L"1";
static pthread_t spare;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t ready = PTHREAD_COND_INITIALIZER;
static void* idle(void* argument) { return argument; }
static void* writer(void* argument)
{
    {
    struct timespec until = {1, 0}; pthread_mutex_lock(&lock); pthread_cond_timedwait(&ready, &lock, &until); pthread_mutex_unlock(&lock); pthread_cond_signal(&ready); pthread_cond_broadcast(&ready);
    }
    task.count = 1;
    shared += 1;
    return argument;
}
int main(void)
{
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    pthread_join(spare, NULL);
    return shared;
}
