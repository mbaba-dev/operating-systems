#include <stdio.h>
#include <lib.h>
#include <unistd.h>

PUBLIC int descendants(int i, int *desc_count, int *top_pid)
{
    message m;
    m.m1_i1 = i;
    if (_syscall(MM, DESCENDANTS, &m) < 0) {
        return -1; 
        }

    *desc_count = m.m1_i1;
    *top_pid = m.m1_i2;

    return 0;
}
