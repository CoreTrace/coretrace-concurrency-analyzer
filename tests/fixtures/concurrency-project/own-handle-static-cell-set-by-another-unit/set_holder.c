// SPDX-License-Identifier: Apache-2.0
// This unit hands set, which main.c defines, the global holder, whose handle the thread then
// replaces (#241).
struct Task;

extern struct Task holder;

void set(struct Task* task);

void set_holder(void)
{
    set(&holder);
}
