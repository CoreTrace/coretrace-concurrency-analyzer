// SPDX-License-Identifier: Apache-2.0
// Writes the bound of the loop of main.c before main (#267).
extern int limit;

__attribute__((constructor)) static void raise_limit(void)
{
    limit = 3;
}
