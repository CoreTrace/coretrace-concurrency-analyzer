// SPDX-License-Identifier: Apache-2.0
// The task whose handle main.c's helper saves the identifier of, and the functions of the other
// unit, which start a thread writing that handle and join it (#241).
#pragma once

#include <pthread.h>

struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
};

extern struct Task holder;

void launch(void);
void finish(void);
