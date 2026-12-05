// SPDX-License-Identifier: Apache-2.0
// The unit defining the global and the function that the fixture
// data_race_locked_handle_undefined_function_may_keep_address_race.c only declares: the function
// keeps the address of main's task in the global, which the thread is then handed (#241).
#include <stddef.h>

struct Task;

struct Task* registry = NULL;

void keep_somewhere(struct Task* task)
{
    registry = task;
}
