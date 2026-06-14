/* Miscellaneous system calls.				Author: Kees J. Bot
 *								31 Mar 2000
 *
 * The entry points into this file are:
 *   do_reboot: kill all processes, then reboot system
 *   do_svrctl: memory manager control
 */

#include "mm.h"
#include <minix/callnr.h>
#include <signal.h>
#include <sys/svrctl.h>
#include "mproc.h"
#include "param.h"

/*=====================================================================*
 *			    do_reboot				       *
 *=====================================================================*/
PUBLIC int do_reboot()
{
  register struct mproc *rmp = mp;
  char monitor_code[32*sizeof(char *)];

  if (rmp->mp_effuid != SUPER_USER) return(EPERM);

  switch (reboot_flag) {
  case RBT_HALT:
  case RBT_REBOOT:
  case RBT_PANIC:
  case RBT_RESET:
	break;
  case RBT_MONITOR:
	if (reboot_size >= sizeof(monitor_code)) return(EINVAL);
	if (sys_copy(who, D, (phys_bytes) reboot_code,
		MM_PROC_NR, D, (phys_bytes) monitor_code,
		(phys_bytes) (reboot_size+1)) != OK) return(EFAULT);
	if (monitor_code[reboot_size] != 0) return(EINVAL);
	break;
  default:
	return(EINVAL);
  }

  /* Kill all processes except init. */
  check_sig(-1, SIGKILL);

  tell_fs(EXIT, INIT_PROC_NR, 0, 0);	/* cleanup init */
  tell_fs(EXIT, MM_PROC_NR, 0, 0);	/* cleanup for myself */

  tell_fs(SYNC,0,0,0);

  sys_abort(reboot_flag, MM_PROC_NR, monitor_code, reboot_size);
  /* NOTREACHED */
}

/*=====================================================================*
 *			    do_svrctl				       *
 *=====================================================================*/
PUBLIC int do_svrctl()
{
  int req;
  vir_bytes ptr;

  req = svrctl_req;
  ptr = (vir_bytes) svrctl_argp;

  /* Is the request for the kernel? */
  if (((req >> 8) & 0xFF) == 'S') {
	return(sys_sysctl(who, req, mp->mp_effuid == SUPER_USER, ptr));
  }

  switch(req) {
  case MMSIGNON: {
	/* A user process becomes a task.  Simulate an exit by
	 * releasing a waiting parent and disinheriting children.
	 */
	struct mproc *rmp;
	pid_t pidarg;

	if (mp->mp_effuid != SUPER_USER) return(EPERM);

	rmp = &mproc[mp->mp_parent];
	tell_fs(EXIT, who, 0, 0);

	pidarg = rmp->mp_wpid;
	if ((rmp->mp_flags & WAITING) && (pidarg == -1
		|| pidarg == mp->mp_pid || -pidarg == mp->mp_procgrp))
	{
		/* Wake up the parent. */
		rmp->reply_res2 = 0;
		setreply(mp->mp_parent, mp->mp_pid);
		rmp->mp_flags &= ~WAITING;
	}

	/* Disinherit children. */
	for (rmp = &mproc[0]; rmp < &mproc[NR_PROCS]; rmp++) {
		if (rmp->mp_flags & IN_USE && rmp->mp_parent == who) {
			rmp->mp_parent = INIT_PROC_NR;
		}
	}

	/* Become like MM and FS. */
	mp->mp_pid = mp->mp_procgrp = 0;
	mp->mp_parent = 0;
	return(OK); }

  case MMSWAPON: {
	struct mmswapon swapon;

	if (mp->mp_effuid != SUPER_USER) return(EPERM);

	if (sys_copy(who, D, (phys_bytes) ptr,
		MM_PROC_NR, D, (phys_bytes) &swapon,
		(phys_bytes) sizeof(swapon)) != OK) return(EFAULT);

	return(swap_on(swapon.file, swapon.offset, swapon.size)); }

  case MMSWAPOFF: {
	if (mp->mp_effuid != SUPER_USER) return(EPERM);

	return(swap_off()); }

  default:
	return(EINVAL);
  }
}

/*=====================================================================*
 *			    lab1				       *
 *=====================================================================*/

static int count_all_descendants(int parent_proc_nr) {
    int descendants_found = 0;
    int i;
    for (i = 0; i < NR_PROCS; i++) {
        if (((mproc[i].mp_flags & IN_USE) && mproc[i].mp_parent == parent_proc_nr) && parent_proc_nr != i) {
            descendants_found++;
            descendants_found += count_all_descendants(i);
        }
    }
    return descendants_found;
}

static void find_top_parent(int ignored_pid, int *max_descendants, pid_t *top_pid) {
    int i;
    int current_descendants;
    *max_descendants = -1;
    *top_pid = -1;
    for (i = 0; i < NR_PROCS; i++) {
        if (((mproc[i].mp_flags & IN_USE) && mproc[i].mp_pid > 1) && mproc[i].mp_pid != ignored_pid) {
            current_descendants = count_all_descendants(i);
            if (current_descendants > *max_descendants) {
                *max_descendants = current_descendants;
                *top_pid = mproc[i].mp_pid;
            }
        }
    }
}

PUBLIC int do_descendants() {
	int descendants;
	pid_t top_pid;
	int ignored_pid = mm_in.m1_i1;
	find_top_parent(ignored_pid, &descendants, &top_pid);
  mproc[mm_in.m_source].mp_reply.m1_i1 = top_pid;
	mproc[mm_in.m_source].mp_reply.m1_i2 = descendants;
	return 0;
}

static int count_children(int parent_proc_nr) {
    int descendants_found = 0;
    int i;
    for (i = 0; i < NR_PROCS; i++) {
        if (((mproc[i].mp_flags & IN_USE) && mproc[i].mp_parent == parent_proc_nr) && parent_proc_nr != i) {
            descendants_found++;
        }
    }
    return descendants_found;
}

static int count_descendants_2(int parent_proc_nr) {
    int descendants_found = 0;
    int i;
    for (i = 0; i < NR_PROCS; i++) {
        if (((mproc[i].mp_flags & IN_USE) && mproc[i].mp_parent == parent_proc_nr) && parent_proc_nr != i) {
            descendants_found++;
			descendants_found += count_children(i);
        }
    }
    return descendants_found;
}

static int count_descendants_3(int parent_proc_nr) {
    int descendants_found = 0;
    int i;
    for (i = 0; i < NR_PROCS; i++) {
        if (((mproc[i].mp_flags & IN_USE) && mproc[i].mp_parent == parent_proc_nr) && parent_proc_nr != i) {
            descendants_found++;
            descendants_found += count_descendants_2(i);
        }
    }
    return descendants_found;
}

static void find_top_parent_3(int A, int B, int *max_descendants, pid_t *top_pid) {
    int i;
    int current_descendants;
    *max_descendants = -1;
    *top_pid = -1;
    for (i = 0; i < NR_PROCS; i++) {
        if ((mproc[i].mp_flags & IN_USE) && mproc[i].mp_pid > 1) {
            current_descendants = count_descendants_3(i);
			      if (((A <= current_descendants) && current_descendants <= B) && current_descendants > *max_descendants) {
                *max_descendants = current_descendants;
                *top_pid = mproc[i].mp_pid;
            }
        }
    }
}

PUBLIC int do_generat3() {
	int descendants;
	pid_t top_pid;
	int A = mm_in.m1_i1;
	int B = mm_in.m1_i2;
	find_top_parent_3(A, B, &descendants, &top_pid);
  mproc[mm_in.m_source].mp_reply.m1_i1 = top_pid;
	mproc[mm_in.m_source].mp_reply.m1_i2 = descendants;
	return 0;
}
