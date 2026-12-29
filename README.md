# User-level round-robin scheduler

A preemptive round-robin scheduler that runs in user space on Linux.
A timer sends `SIGALRM` every quantum; the signal handler switches from the
running task back to the scheduler, which picks the next task from a
first-in, first-out ready queue.

## Build and run

```
make            # build everything that exists so far
make check      # check that the headers compile
make test       # build and run every test in tests/
make test-queue # build and run one test (tests/test_queue.c)
make run        # build and run the demo
make clean      # delete build output
```

Needs Linux with `gcc` and `make`. Compiled as C11 with POSIX features
turned on (`-std=c11 -D_XOPEN_SOURCE=700`).

## Building on macOS or Windows

Only build and test on Linux. On macOS, `gcc` is really clang and
`ucontext` is deprecated and unreliable, so results there mean nothing.
On Windows, use WSL2 and follow the Linux steps above. On a Mac, use Docker.

### One-time setup (Mac)

1. Install and start [Docker Desktop](https://www.docker.com/products/docker-desktop/).
2. From the repo folder, create a container that has the repo mounted at `/w`:

   ```
   docker run -d --name sched-dev -v "$PWD":/w -w /w ubuntu:24.04 sleep infinity
   docker exec sched-dev bash -c "apt-get update && apt-get install -y build-essential gdb valgrind"
   ```

The container keeps running in the background with the tools installed.
Files you edit on the Mac show up inside it immediately.

### Every time

```
docker exec -it sched-dev bash    # open a shell in the container (from any folder)
make clean                        # always first, so binaries built on the Mac aren't reused
make                              # must print no warnings
make test                         # run every test
valgrind --leak-check=full ./build/test_task
exit                              # leave the container (it keeps running)
```

In the valgrind output, `All heap blocks were freed` and
`ERROR SUMMARY: 0 errors` mean the test passed. The "client switching
stacks?" warnings are expected with `ucontext`. Invalid reads or writes are not.

### Managing the container

```
docker start sched-dev     # after restarting the Mac or Docker
docker rm -f sched-dev     # delete it (redo the one-time setup to get it back)
```

If you only need a shell once, this starts a throwaway container instead.
It is deleted on `exit`, so the tools have to be reinstalled each time:

```
docker run --rm -it -v "$PWD":/w -w /w ubuntu:24.04 bash
apt update && apt install -y build-essential gdb valgrind
```

## Layout

| Folder / file | What goes there | Task |
|---|---|---|
| `include/scheduler.h` | Public interface used by demo and tests | T03 |
| `include/sched_internal.h` | Functions the modules call on each other | T03 |
| `src/timer.c` | `sigaction` + `setitimer` | T08 |
| `src/signals.c` | `block_alarm` / `unblock_alarm` | T09 |
| `src/task.c` | `task_create`, `task_destroy` | T10, T11 |
| `src/queue.c` | Ready queue | T12 |
| `src/scheduler.c` | `sched_init`, `sched_run`, `task_yield`, SIGALRM handler | T14, T15, T16 |
| `tests/test_<name>.c` | One test program per file | all |
| `demo/` | Demo tasks and the demo `main()` | T19, T21 |

The Makefile picks up new files in these folders automatically.
