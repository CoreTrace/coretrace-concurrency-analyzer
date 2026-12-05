// SPDX-License-Identifier: Apache-2.0
// The threads both units start: rewriting installs the spare's handle in place of its own (#241).
#pragma once

#include "worker.hpp"

static void* idle(void*)
{
    return nullptr;
}

static void* rewriting(void* argument)
{
    Task* task = static_cast<Task*>(argument);
    task->thread = task->spare;
    shared += 1;
    return nullptr;
}
