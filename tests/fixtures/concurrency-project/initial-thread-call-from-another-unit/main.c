// SPDX-License-Identifier: Apache-2.0
// Unit of main: its initial thread calls run_other, which another unit defines, then reads shared
// once run_other has returned (#241).
int shared;

void run_other(void);

int main(void)
{
    run_other();
    return shared;
}
