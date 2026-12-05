what is a process ?
process is the instance of the running program in execution



kernel starts the pid 1 - systemd
how the systemd starts the other process ?
	- how sshd run bash
	- user processes are created in bash
	- fork syscall is called in the bash for user processes
		- creates the exact copy ,except  pid and other things
	- exec syscall is called to invoke the program in the process

```c
#include <unistd.h>
#include <sys/wait.h>
#include <stdio.h>

int main(){
 pid_t pid;
 if((pid = fork())==0){// fork will return a pid, that'll be or will not be zero
	 // we are the child
	 execlp("ls", "ls", NULL);// child is replaced with ls's program
	 printf("we should never get here \n");
 }
 else{
 // we are the parent
 int status;
 waitpid(pid, &status, 0);// parent is stopped waiting for the child
 // if we didn't wait the child will terminate and will not be cleared, thus creating a zombie process
 // Z defunct ("zombie") process, terminated but not reaped by its parent
 }
}
```

```shell
➜  process git:(main) ✗ strace -f -e '%process' ./p
execve("./p", ["./p"], 0x7fff1ae8a148 /* 29 vars */) = 0
clone(child_stack=NULL, flags=CLONE_CHILD_CLEARTID|CLONE_CHILD_SETTID|SIGCHLD, child_tidptr=0x7e8371d21a10) = 1251
strace: Process 1251 attached
[pid  1250] wait4(1251 <unfinished ...>
[pid  1251] execve("/usr/local/cuda-13.5/bin/ls", ["ls"], 0x7ffe38c59678 /* 29 vars */) = -1 ENOENT (No such file or directory)
[pid  1251] execve("/usr/local/sbin/ls", ["ls"], 0x7ffe38c59678 /* 29 vars */) = -1 ENOENT (No such file or directory)
[pid  1251] execve("/usr/local/bin/ls", ["ls"], 0x7ffe38c59678 /* 29 vars */) = -1 ENOENT (No such file or directory)
[pid  1251] execve("/usr/sbin/ls", ["ls"], 0x7ffe38c59678 /* 29 vars */) = -1 ENOENT (No such file or directory)
[pid  1251] execve("/usr/bin/ls", ["ls"], 0x7ffe38c59678 /* 29 vars */) = 0
 p   p.c  'process lifecycle.md'
[pid  1251] exit_group(0)               = ?
[pid  1251] +++ exited with 0 +++
<... wait4 resumed>, [{WIFEXITED(s) && WEXITSTATUS(s) == 0}], 0, NULL) = 1251
--- SIGCHLD {si_signo=SIGCHLD, si_code=CLD_EXITED, si_pid=1251, si_uid=1000, si_status=0, si_utime=0, si_stime=1 /* 0.01 s */} ---
exit_group(0)                           = ?
+++ exited with 0 +++
```


Sleep:
https://perso.uclouvain.be/tom.barbette/understanding-sleeping-mechanism-in-linux-kernel/


Process Group:
Collection of processes


Session:
Collection of process groups

process 1 - systemd - no parent
