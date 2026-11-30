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
 }
}