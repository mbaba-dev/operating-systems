#include <stdio.h>
#include <lib.h>
#include <unistd.h>
#include <minix/callnr.h>

PUBLIC int generat3(int A, int B, int *desc_count, int *top_pid)
{
    message m;
    m.m1_i1 = A;
    m.m1_i2 = B;
    if (_syscall(MM, GENERAT3, &m) < 0) {
        return -1; 
        }
        
    *desc_count = m.m1_i1;
    *top_pid = m.m1_i2;

    return 0;
}
