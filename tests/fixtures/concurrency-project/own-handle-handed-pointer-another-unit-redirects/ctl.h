// SPDX-License-Identifier: Apache-2.0
// The task whose handles a thread swaps, the control block whose field points to the task a
// helper hands its thread, main's control block, and the pointer to a control block another unit
// sets (#241).
#pragma once

#include <pthread.h>

struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
};

struct Ctl
{
    struct Task* task;
};

extern struct Ctl control;
extern struct Ctl* redirect;
