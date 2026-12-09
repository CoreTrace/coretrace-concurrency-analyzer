// SPDX-License-Identifier: Apache-2.0
void start_detached(void);
void start_other(void);

int main(void)
{
    start_detached();
    start_other();
    return 0;
}
