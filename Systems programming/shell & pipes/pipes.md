```c
#include <unistd.h>

int main() {
	// implement ls | wc
	int fds[2];
	pipe(fds);

	if (fork() == 0) {
	    //attach write end of pipe with stdout of ls
		dup2(fds[1], 1);
		execlp("ls", "ls", NULL);
	}
	dup2(fds[0],0);//attach read end of pipe with stdin of wc
	execlp("wc", "wc", NULL);
}
```

Widowing the pipe:
**"Widowing the pipe"** (often referred to in Unix/systems programming as leaving **dangling/orphaned file descriptors** or failing to close unused pipe ends across forked processes) happens when one or more processes keep an extra reference to a pipe's read end (`fds[0]`) or write end (`fds[1]`) open after `fork()`/`dup2()`, **orphaning** the intended reader or writer so it either never sees EOF or blocks indefinitely.

In your snippet above, **neither `close()` is called anywhere**, so both the read end and the write end end up with **two active file descriptors** across the two processes (`ls` and `wc`).

---

### 1. Why There Are Two Writers and Two Readers in Your Snippet

Before `fork()`, the parent process calls `pipe(fds)`, creating two entries in its file descriptor table:

* `fds[0]` $\rightarrow$ **Read end** of the kernel pipe buffer
* `fds[1]` $\rightarrow$ **Write end** of the kernel pipe buffer

When `fork()` runs, the child inherits a copy of that file descriptor table. Now **both** processes hold `fds[0]` and `fds[1]`:

| Process | Role After `exec` | Read-End FDs Held | Write-End FDs Held | What Happens to Each FD |
| --- | --- | --- | --- | --- |
| **Child** | Becomes `ls` | `fds[0]` *(unused)* | `fds[1]` **and** `fd 1` *(via `dup2(fds[1], 1)`)* | **2 write FDs** + **1 read FD** |
| **Parent** | Becomes `wc` | `fds[0]` **and** `fd 0` *(via `dup2(fds[0], 0)`)* | `fds[1]` *(unused)* | **2 read FDs** + **1 write FD** |

Total across the system right after `fork()` + `dup2()`:

* **2 open file descriptors pointing to the write end** (`child: fds[1]`, `child: fd 1`)—and if the parent also keeps `fds[1]`, there are **3**!
* **2 open file descriptors pointing to the read end** (`parent: fds[0]`, `parent: fd 0`)—and if the child also keeps `fds[0]`, there are **3**!

*(Note: In kernel terms, there is one pipe buffer with a read side and a write side; having multiple open file descriptors to a side increments that side's reference count in the kernel.)*

---

### 2. What "Widowing" Breaks: The Two Failure Modes

Leaving extra descriptors open turns a clean producer-consumer stream into a resource leak or hang:

#### A. Writer Never Closes $\rightarrow$ Reader (`wc`) Hangs Waiting for EOF

`wc` reads from `fd 0` in a loop until `read()` returns `0` (EOF). The kernel only signals EOF on a pipe when **every single file descriptor** referring to the **write end** across **all processes** has been closed.

* In your snippet, the parent (`wc`) still holds `fds[1]` open!
* Even after the child (`ls`) finishes and exits (closing its `fd 1` and `fds[1]`), the kernel's **write-end reference count is still `1**` because `wc` itself still has `fds[1]` open.
* Therefore, once `ls` finishes writing and `wc` reads all bytes from the buffer, `wc`'s next `read()` **blocks forever** waiting for more bytes that can never arrive (because `wc` never writes to `fds[1]`). Your `./sp` program will **hang** instead of printing `18  24  202` and exiting.

#### B. Reader Keeps Extra Read FDs / Pipe Stays Alive Unnecessarily

* If a process keeps an unused `fds[0]` open when it only writes, it holds an unnecessary reference to the read end. If all *intended* readers exit while an unintended process still holds `fds[0]` open, the read side isn't torn down as expected, and any writer writing to a pipe with **zero** open read descriptors would normally receive `SIGPIPE` / `EPIPE`—whereas an extra open read FD keeps the pipe's read side alive artificially.
* Also, every open file descriptor consumes a slot in the per-process fd table and a kernel file description reference. In a loop or a long-running shell spawning many pipelines, leaking unclosed `fds[0]`/`fds[1]` exhausts file descriptor limits (`EMFILE` / `ulimit -n`).

---

### 3. Why Your Earlier `shellPipes.c` Worked While This Snippet Hangs

Compare the two versions:

* **Earlier `shellPipes.c`:**
* Child called `close(fds[0]); close(fds[1]);` $\rightarrow$ only `fd 1` remained open as a write FD in the child, and `0` read FDs in the child.
* Parent called `close(fds[0]); close(fds[1]);` $\rightarrow$ only `fd 0` remained open as a read FD in the parent, and `0` write FDs in the parent.
* When `ls` exited, its `fd 1` closed $\rightarrow$ write-end refcount hit `0` $\rightarrow$ `wc` saw EOF and exited cleanly.


* **Current snippet (missing all four `close()` calls):**
* Parent (`wc`) retains `fds[1]` (a write FD on its own pipe!).
* `ls` writes its output, exits, and `wc` reads the output—then `wc` blocks on `read(0, ...)` forever because `fds[1]` is still open in `wc`.



### Rule of Thumb for Pipes After `fork()`

1. **In the writer (`ls`):** Close `fds[0]` (never reads), `dup2(fds[1], 1)`, then close `fds[1]` (since `fd 1` now owns the write end).
2. **In the reader (`wc`):** Close `fds[1]` (never writes), `dup2(fds[0], 0)`, then close `fds[0]` (since `fd 0` now owns the read end).

```c
#include <unistd.h>

int main() {
	// implement ls | wc
	int fds[2];
	pipe(fds);

	if (fork() == 0) {
		// child
	    // attach write end of pipe with stdout of ls
		dup2(fds[1], 1);
		execlp("ls", "ls", NULL);
	}
	// parent
	dup2(fds[0],0);//attach read end of pipe with stdin of wc
	close(fds[1]); // close it's own copy of write end
	execlp("wc", "wc", NULL);
}
```