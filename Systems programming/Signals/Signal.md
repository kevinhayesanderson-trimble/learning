exceptional control flow, kind of a software interrupt
the OS enqueues an signal for the process
the process scheduler invokes signal handler for the process instead of usual fetch-decode-execute cycle

in recovery, the OS goes to the same code that caused the signal
