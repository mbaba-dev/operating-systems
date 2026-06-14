#include <lib.h>
#include <unistd.h>
#include <minix/callnr.h>

PUBLIC int changegroup(pid, group)
int pid;
int group;
{
  message m;
  m.m1_i1 = pid;
  m.m1_i2 = group;
  return _syscall(MM, CHANGEGROUP, &m);
}
