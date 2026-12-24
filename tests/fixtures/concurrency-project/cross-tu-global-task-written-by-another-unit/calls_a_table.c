// SPDX-License-Identifier: Apache-2.0
// step calls the functions of a table, which another unit defines (#241, #267).
void first(void);
void second(void);

static void (*const steps[2])(void) = {first, second};

void step(void)
{
    for (int i = 0; i < 2; ++i)
        steps[i]();
}
