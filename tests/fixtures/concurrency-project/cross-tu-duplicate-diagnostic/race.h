// SPDX-License-Identifier: Apache-2.0
// A helper defined in a header, so that every unit including it holds its own copy: it starts a
// thread that writes counter, and reads counter before joining it.
#pragma once

#include <pthread.h>
#include <stddef.h>

extern int counter;

static void* bump(void* argument)
{
    (void)argument;
    counter += 1;
    return NULL;
}

static inline void race_here(void)
{
    pthread_t thread;
    pthread_create(&thread, NULL, bump, NULL);
    int seen = counter;
    pthread_join(thread, NULL);
    (void)seen;
}
