// SPDX-License-Identifier: Apache-2.0
// Other units may name the task. The writer calls functions of the C and POSIX libraries, which run
// no code of theirs: main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <ctype.h>
#include <locale.h>
#include <math.h>
#include <pthread.h>
#include <signal.h>
#include <stddef.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <wchar.h>
#include <wctype.h>

struct Task
{
    int count;
    pthread_t thread;
};

struct Task task;
static char text[64] = "a";
static wchar_t wide[8] = L"a";
static double real;
static int shared;

static void* writer(void* argument)
{
    (void)argument;
    time_t now = time(NULL);
    task.count += isalnum(text[0]) + iswspace(L'a') + (int)lround(real);
    task.count += wcscmp(wide, L"b") + (int)mbstowcs(wide, text, 8);
    ctime_r(&now, text);
    real = difftime(now, 0) + drand48() + fma(real, real, real);
    sigset_t signals;
    sigemptyset(&signals);
    sigaddset(&signals, SIGINT);
    task.count += dup2(1, 2) + (int)getuid() + isatty(1);
    setlocale(LC_ALL, "C");
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
