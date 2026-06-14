#include <lib.h>
#include <unistd.h>
#include <minix/callnr.h>

PUBLIC int gettime(pid)
int pid;
{
  message m;
  m.m1_i1 = pid;
  return _syscall(MM, GETTIME, &m);
}
