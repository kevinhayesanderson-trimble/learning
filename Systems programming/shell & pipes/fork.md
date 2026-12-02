how the fork works in the code ?

```c
childpids[i] = fork();

if(childpids[i] == 0){
//child path
}

//parent path

```

the fork creates a second process with the same program state

fork() returns the child pid

 the child enters the 
```c
if (childpids[i] == 0) 
```
this is the child branch , inside this block,
all the operations are done by the child process, and the parent process will not execute this block.

how exactly ?
fork() is making a second execution of the program at the point.
The operating system makes pid equal to 0 in the child, and equal to the child’s process ID in the parent. The compiler doesn’t need to know which process is which; it compiles ordinary if statements. Each process checks its own pid value, and the condition selects its path.

so when both child and parent come to the if block condition, one(child) enters the if and other(parent) enters the else

CoW - copy on write
vfork
posix_spawn
clone

