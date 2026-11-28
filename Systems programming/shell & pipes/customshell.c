// execute a program by name
// support a few buitins (e.g quit, help)
// do this in a loop
// no support for strings (tokenize by whitespace and tabs)
// handle EOF and SIGINT coorectly(EOF should terminate shell, SIGINT should terminate child)

//1. implement REPL, but echoing instead of eval'ing (fgets/printf, ie not readline)
//2. tokenize prompt, print argc/argv (strtok)
//3. actually execute (fork/execvp)
//4. refactor/details, check success criteria incl signal handling
//5. handle pipes

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <signal.h>

//TODO: update SIGINT forwarding for pipelines

volatile pid_t childpid = 0;

void sigint_handler(int sig){
    int saved_errno = errno;
    if (childpid > 0 && kill(childpid, SIGINT) == -1 && errno != ESRCH) {
        static const char message[] = "Error sending SIGINT to child\n";
        (void)write(STDERR_FILENO, message, sizeof(message) - 1);
    }
    errno = saved_errno;
}

#define MAX_PROMPT 4096
#define MAX_CMDS 8
#define MAX_ARGV 256
#define PROMPT "> "
#define SEP " \t\n"

int main(){
    if (signal(SIGINT, sigint_handler) == SIG_ERR) {
        perror("signal");
        return 1;
    }

    char prompt[MAX_PROMPT];
    int cmdi, argi;
    char *cmds[MAX_CMDS][MAX_ARGV];
    char *tok;

    while(1){
        printf(PROMPT);
        if (NULL == fgets(prompt, MAX_PROMPT, stdin) && ferror(stdin)) {
            perror("fgets error");
            exit(1);
        }
        if(feof(stdin))exit(0);

        // tokenize
        cmdi = 0;
        argi = 0;
        
        tok = strtok(prompt, SEP);
        while (1) {
            cmds[cmdi][argi++]= tok;
            if (tok == NULL) {
                break;
            }
            tok = strtok(NULL, SEP);
            if(tok && strcmp(tok, "|") == 0){
                cmds[cmdi++][argi] = NULL;
                argi=0;
                tok = strtok(NULL, SEP);
            }
        }

        // char * ptok;
        // for (int i=0; i<=cmdi; i++) {
        //     int j =0;
        //     while ((ptok = cmds[i][j++]) != NULL) {
        //         printf("%s ", ptok);
        //     }
        //     printf("\n");
        // }

        // eval
        if(cmds[0][0] == 0) continue;

        if(0 == strcmp(cmds[0][0], "quit")) exit(0);
        if(0 == strcmp(cmds[0][0], "help")) {
            printf("Welcome to my shell, builtins are quit and help\n");
            continue;
        }

        /* in a loop
        fork and exec every cmd
        for all but the final cmd, create a pipe
        e.g. for A | B | C, create pipes alongside A and B
        each cmd but the last will write to the newly created pipe's write end
        parent will save the read fd for the new pipe, so that the next cmd can read
        all unsed pipe ends should be closed(don't forget the duplicated fds on the fork)
        TODO:
        1. check return value of dup2 and close
        2. clean up after failed fork or exec
        3. guard against the max cmds 
        */

        /*
        Fork and exec one process for each command.
        All commands except the final command create a pipe.
        For example, A | B | C creates one pipe for A -> B and
        another pipe for B -> C.
        */
        int fds[2];

        /*
        infd stores the read end of the pipe leading into the current
        command. It starts at 0 so the first command reads from stdin.
        */
        int infd = 0;
        int childpids[cmdi +1];
        for (int i = 0; i<=cmdi; i++) {
            /*
            pipe(fds) creates an in-memory pipe:
                fds[0] = read end
                fds[1] = write end
            The final command does not need a new pipe.
            */
            if (i != cmdi) pipe(fds);
    
            if((childpids[i] = fork()) < 0) {
                perror("fork error");
                exit(1);
            }

            if (childpids[i] == 0){// child
                if(i != cmdi){
                    /*
                    This command writes to the pipe instead of stdout.
                    dup2(fds[1], 1) replaces stdout (fd 1) with the write
                    end of the pipe, then closes the original pipe fds.
                    */
                    dup2(fds[1], 1);
                    close(fds[1]);
                    close(fds[0]);
                }

                /*
                Replace stdin (fd 0) with infd.
                The first command keeps fd 0 as the original stdin.
                Later commands read from the previous pipe.
                */
                dup2(infd, 0);
                
                /*
                Replace this child process with the requested command.
                execvp searches the PATH for the executable.
                */
                if(execvp(cmds[i][0], cmds[i]) < 0){
                    perror("execvp error");
                    exit(1);
                }
                // We should never get here because execvp replaces the process.
                exit(1);
            }

            /*
            Parent: save the read end for the next command.
            Close the write end after forking, because the parent never
            writes to this pipe. This also prevents later reads from
            waiting forever for EOF.
            */
            infd = fds[0];
            if(i != cmdi)
                close(fds[1]);

        }

        /*
        Wait for every child process to finish before returning to
        the shell prompt.
        */
        int status;
        for(int i = 0; i<= cmdi; i++){
            waitpid(childpids[i], &status, 0);
        }
        childpid=0;
        
    }
}