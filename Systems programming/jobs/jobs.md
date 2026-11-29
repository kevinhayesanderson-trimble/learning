Prerequisites:

|    Signal     |        Trigger / Source        |            Default Action             |    Typical Job Controller Handling    |
| :-----------: | :----------------------------: | :-----------------------------------: | :-----------------------------------: |
| **`SIGINT`**  |             Ctrl+C             |               Terminate               | Ignore in parent; default in children |
| **`SIGTSTP`** |             Ctrl+Z             |                 Stop                  | Ignore in parent; default in children |
| **`SIGQUIT`** |        Ctrl+\|Core dump        | Ignore in parent; default in children |                                       |
| **`SIGTTIN`** |        Background read         |                 Stop                  | Ignore in parent; default in children |
| **`SIGTTOU`** | Background write / `tcsetpgrp` |                 Stop                  | Ignore in parent; default in children |
| **`SIGCHLD`** |     Child exit/stop/resume     |                Ignore                 |    Catch and reap with `waitpid()`    |
| **`SIGCONT`** |      `fg` / `bg` command       |               Continue                | Sent by parent to child process group |
| **`SIGTERM`** |         `kill` command         |               Terminate               |    Forward to children on shutdown    |
| **`SIGKILL`** |       `kill -9` command        |               Terminate               |     Sent to unresponsive children     |
| **`SIGHUP`**  |        Terminal closed         |               Terminate               | Catch, forward to all jobs, then exit |

Sessions and Process Groups represent the physical/kernel-level groupings managed by the operating system, whereas Jobs are a logical/user-level abstraction managed entirely by your shell.


implementing a custom job control:
state diagram:
![[jobs_states.drawio (1).png]]

objectives:
1. Ctrl+z should stop fgpg(foreground process group)
	1. shells should show prompt, can see state of the process
2. 'jobs' should list jobs
3. fg and bg should perform correct state transitions
	1. observe which pg is in fg
	2. jobs should show state

state transition test:
```shell
sleep 777
^Z> jobs
[0] Stopped sleep 777
bg %0
ps -o stat,pid,command | grep 777
S 4601 sleep 777
S 4603 grep 777
jobs
[0] Background sleep 777
kill -s SIGTSTP 4601
jobs
[0] Stopped sleep 777
bg %0
kill 4601
jobs
```

Read , lines 60 to 115
Completed with input: {
  "path": "C:\\Users\\kevin\\learning\\Systems programming\\jobs\\jobControlShell.c",
  "view_range": [
    60,
    115
  ]
}

Read , lines 150 to 245
Completed with input: {
  "path": "C:\\Users\\kevin\\learning\\Systems programming\\jobs\\jobControlShell.c",
  "view_range": [
    150,
    245
  ]
}

Read , lines 245 to 311
Completed with input: {
  "path": "C:\\Users\\kevin\\learning\\Systems programming\\jobs\\jobControlShell.c",
  "view_range": [
    245,
    311
  ]
}

Here’s the sequence. **`ST_STOPPED`, `ST_BG`, and `ST_DEFAULT` are your shell’s job-table states**; the letters shown by `ps` are Linux process states, a separate thing.

| What happened | Shell job state |
|---|---|
| `sleep 777` starts | `ST_FG` |
| Ctrl+Z stops it | `ST_STOPPED` |
| `bg %0` resumes it | `ST_BG` |
| `kill -s SIGTSTP 4601` stops it again | `ST_STOPPED` |
| Another `bg %0` resumes it | `ST_BG` |
| `kill 4601` terminates it | `ST_DEFAULT` (slot is free) |

### Step by step

1. **`sleep 777`**  
   The shell creates a job in slot 0, marks it foreground (`ST_FG`), and waits. The `sleep` process is in its own process group.

2. **Ctrl+Z**  
   The shell’s `SIGTSTP` handler forwards the stop signal to the foreground process group. `sleep` stops. The shell receives `SIGCHLD`; its handler uses `waitpid(..., WUNTRACED)` to learn that the child stopped, then changes slot 0 to `ST_STOPPED`. The shell returns to its prompt.

3. **`jobs`**  
   It displays the stored state: `[0] Stopped sleep 777`.

4. **`bg %0`**  
   Your `bg` code sends `SIGCONT` to job 0’s process group and, if that succeeds, sets its state to `ST_BG`. It returns to the prompt instead of waiting for `sleep`.

   One parsing detail: this code uses `atoi` on the argument. `%0` happens to become `0` because `atoi` sees no number at the start and returns zero. So `%0` works accidentally; `bg 0` is the clearer form. Invalid text like `bg abc` would also be interpreted as job 0.

5. **`ps -o stat,pid,command | grep 777`**  
   The `S` beside PID 4601 means Linux sees `sleep` as sleeping—expected while it is counting down. **A stopped process would usually show `T`, not `S`.** `ps`’s `S` is unrelated to your shell’s `ST_STOPPED` or `ST_BG` labels.

6. **`kill -s SIGTSTP 4601`**  
   This sends `SIGTSTP` directly to PID 4601. Since `sleep` stops, the shell gets `SIGCHLD` and changes its job state back to `ST_STOPPED`.

7. **`bg %0` again**  
   The shell sends `SIGCONT`; the process resumes and the job becomes `ST_BG` again.

8. **`kill 4601`**  
   Without `-s`, `kill` sends `SIGTERM` by default. `sleep` terminates, the shell receives `SIGCHLD`, and the handler changes the job’s state to `ST_DEFAULT`. `jobs` prints nothing because that slot is now free.

The key transitions implemented in the shell are:

```text
ST_FG  -- Ctrl+Z / stopped child --> ST_STOPPED
ST_STOPPED -- bg / SIGCONT ------> ST_BG
ST_BG -- stopped child ----------> ST_STOPPED
ST_BG or ST_FG -- child exits ---> ST_DEFAULT
```