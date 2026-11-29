/*
1. handle Ctrl+Z, handle sigtstp
2. handle sigchld
3. implement fg and bg
*/

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define MAX_PROMPT 4096
#define MAX_CMDS 8
#define MAX_ARGV 256
#define MAX_JOBS 8
#define PROMPT "> "
#define SEP " \t\n"

#define ST_DEFAULT 0
#define ST_STOPPED 1
#define ST_FG 2
#define ST_BG 3

char *state_names[4] = {"Default", "Stopped", "Foreground", "Background"};

struct job_t {
  pid_t pgid;
  int state;
  char prompt[4096];
};

struct job_t jobs[MAX_JOBS] = {0};

pid_t getfgpg(void) {
  for (int jid = 0; jid < MAX_JOBS; jid++) {
    if (jobs[jid].state == ST_FG) {
      return jobs[jid].pgid;
    }
  }
  return 0;
}

// comes from the kernel when the user presses Ctrl+C, which is SIGINT
void sigint_handler(int sig) {
  pid_t fgpg = getfgpg();
  if (!fgpg)
    return;

  // how sending SIGINT to the fg process group works:
  // killpg sends the signal to all the processes in the process group, which is
  // what we want. The kernel will then send SIGINT to all the processes in that
  // process group, which will terminate them.
  if (killpg(fgpg, SIGINT) <
      0) // sends sigint to all the process in the process group
    perror("Error sending SIGINT to child");
  return;
}

// comes from the kernel when the user presses Ctrl+Z, which is SIGTSTP
void sigtstp_handler(int sig) {
  pid_t fgpg = getfgpg();
  if (!fgpg)
    return; // if no fp

  // forward it the fg pg
  if (killpg(fgpg, SIGTSTP) <
      0) { // Send SIGTSTP to that group, which asks its processes to stop,
           // stops all the process in the process group
    perror("Error forwarding SIGSTP");
  }
  return;
}

// when the child processes chages state,
// this signal is from the kernel to the parent process, which is the shell
void sigchild_handler(int sig) {
  int status, jid;
  pid_t childpid;

  // how waitpid works:
  // waitpid(-1, &status, WNOHANG | WUNTRACED) waits for any child process to
  // change state (exit or stop) without blocking the parent process. WNOHANG
  // means that if no child has exited, waitpid will return immediately instead
  // of blocking. WUNTRACED means that waitpid will also return if a child has
  // stopped (not just exited).
  //-1 means wait for any child process.
  while ((childpid = waitpid(-1, &status, WNOHANG | WUNTRACED)) > 0) {
    // check if the child exited normally or was terminated by a signal
    if (WIFEXITED(status) || WIFSIGNALED(status)) {
      for (jid = 0; jid < MAX_JOBS; jid++) {
        if (jobs[jid].pgid == childpid) {
          jobs[jid].state = ST_DEFAULT;
        }
      }
    } else if (WIFSTOPPED(
                   status)) { // check if the child was stopped by a signal
      for (jid = 0; jid < MAX_JOBS; jid++) {
        if (jobs[jid].pgid == childpid) {
          jobs[jid].state = ST_STOPPED;
        }
      }
    }
  }
}

int main() {
  if (signal(SIGINT, sigint_handler) == SIG_ERR) {
    perror("signal");
    return 1;
  }

  if (signal(SIGTSTP, sigtstp_handler) == SIG_ERR) {
    perror("signal sigtstp error");
    return 1;
  }

  if (signal(SIGCHLD, sigchild_handler) == SIG_ERR) {
    perror("signal sigchld error");
    return 1;
  }

  char prompt[MAX_PROMPT], prompt_copy[MAX_PROMPT];
  int cmdi, argi, jid;
  char *cmds[MAX_CMDS][MAX_ARGV];
  char *tok;

  while (1) {
    printf(PROMPT);
    if (NULL == fgets(prompt, MAX_PROMPT, stdin) && ferror(stdin)) {
      perror("fgets error");
      exit(1);
    }
    if (feof(stdin))
      exit(0);

    // tokenize
    cmdi = 0;
    argi = 0;

    strncpy(prompt_copy, prompt, MAX_PROMPT);
    tok = strtok(prompt, SEP);
    while (1) {
      cmds[cmdi][argi++] = tok;
      if (tok == NULL) {
        break;
      }
      tok = strtok(NULL, SEP);
      if (tok && strcmp(tok, "|") == 0) {
        cmds[cmdi++][argi] = NULL;
        argi = 0;
        tok = strtok(NULL, SEP);
      }
    }

    // eval

    // no command
    if (cmds[0][0] == 0)
      continue;

    // built-ins
    if (0 == strcmp(cmds[0][0], "quit"))
      exit(0);
    if (0 == strcmp(cmds[0][0], "help")) {
      printf("Welcome to my shell, builtins are quit and help\n");
      continue;
    }
    if (0 == strcmp(cmds[0][0], "jobs")) {
      for (int jid = 0; jid < MAX_JOBS; jid++) {
        if (jobs[jid].state == ST_DEFAULT)
          continue;
        printf("[%d]\t%s\t%s", jid, state_names[jobs[jid].state],
               jobs[jid].prompt);
      }
      continue;
    }
    if (0 == strcmp(cmds[0][0], "bg")) {
      int jid = atoi(cmds[0][1]);
      if (jid < 0 || jid >= MAX_JOBS || jobs[jid].state == ST_DEFAULT) {
        printf("invalid job id %d/n", jid);
        continue;
      }
      // send the sigcont(continue execution) to the user specified job id
      if (killpg(jobs[jid].pgid, SIGCONT) < 0) {
        perror("Error forwarding SIGCONT");
        continue;
      }

      jobs[jid].state = ST_BG;
      continue;
    }
    if (0 == strcmp(cmds[0][0], "fg")) {
      int jid = atoi(cmds[0][1]);
      if (jid < 0 || jid >= MAX_JOBS || jobs[jid].state == ST_DEFAULT) {
        printf("invalid job id %d/n", jid);
        continue;
      }
      // send the sigcont(continue execution) to the user specified job id
      if (killpg(jobs[jid].pgid, SIGCONT) < 0) {
        perror("Error forwarding SIGCONT");
        continue;
      }

      jobs[jid].state = ST_FG;
      while (jobs[jid].state == ST_FG) sleep(1); // wait till the just fore grounded job to finish
      continue;
    }

    // job slot search
    // if no job slot available, error and continue
    // if jid is max_jobs here, it means no job slot available
    for (jid = 0; jid < MAX_JOBS && jobs[jid].state != ST_DEFAULT; jid++)
      ;
    if (jid == MAX_JOBS) {
      fprintf(stderr, "job table is full\n");
      continue;
    }

    // jid is index of the first free slot
    jobs[jid].state = ST_FG;
    jobs[jid].pgid = 0;
    strcpy(jobs[jid].prompt, prompt_copy);

    // block SIGCHLD while forking and execing children to avoid race conditions
    // In this program, the shell later creates child processes and records
    // their IDs.
    // Blocking SIGCHLD helps ensure its signal handler won’t run in the middle
    // of that setup. The signal can remain pending and be handled after the
    // shell unblocks it later.
    sigset_t child_mask, previous_mask;
    sigemptyset(&child_mask);
    sigaddset(&child_mask, SIGCHLD); // put SIGCHLD in the mask
    if (sigprocmask(SIG_BLOCK, &child_mask, &previous_mask) <
        0) // sigprocmask is used to block SIGCHLD signals while the shell is
           // forking and execing child processes. This prevents the signal
           // handler from being invoked in the middle of setting up the child
           // processes, which could lead to race conditions.
    {
      perror("sigprocmask");
      jobs[jid].state = ST_DEFAULT;
      continue;
    }

    int fds[2];
    int infd = 0;
    int childpids[cmdi + 1];
    for (int i = 0; i <= cmdi; i++) {
      if (i != cmdi)
        pipe(fds);

      // fork
      if ((childpids[i] = fork()) < 0) {
        perror("fork error");
        sigprocmask(SIG_SETMASK, &previous_mask,
                    NULL); // unblock SIGCHLD, restore previous signal mask
        jobs[jid].state = ST_DEFAULT;
        exit(1);
      }

      if (childpids[i] == 0) { // child
        sigprocmask(SIG_SETMASK, &previous_mask,
                    NULL); // unblock SIGCHLD, restore previous signal mask
        if (i != cmdi) {
          dup2(fds[1], 1);
          close(fds[1]);
          close(fds[0]);
        }

        dup2(infd, 0);

        // exec
        if (execvp(cmds[i][0], cmds[i]) < 0) {
          perror("execvp error");
          exit(1);
        }
        // We should never get here because execvp replaces the process.
        exit(1);
      }

      /*
      Parent:
      fgpg is the very first process id
      */
      if (i == 0) {
        jobs[jid].pgid =
            childpids[i]; // parent saves that child’s PID in the job table as
                          // the job’s process-group ID.
      }
      setpgid(childpids[i], childpids[0]); // setting all the childs to a new pg
      // of id of the very first child
      infd = fds[0];
      if (i != cmdi)
        close(fds[1]);
    }

    if (sigprocmask(SIG_SETMASK, &previous_mask, NULL) <
        0) // unblock SIGCHLD, restore previous signal mask
    {
      perror("sigprocmask");
      exit(1);
    }

    // wait for the foreground job to finish
    while (jobs[jid].state == ST_FG) { // TODO account for natural exit
      sleep(1);
    }
  }
}