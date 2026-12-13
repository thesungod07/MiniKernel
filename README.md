# MiniKernel

A from-scratch operating system kernel written in C11 that executes real assembled programs on top of a custom 32-bit simulated CPU.

![Language](https://img.shields.io/badge/language-C11-blue)
![Dependencies](https://img.shields.io/badge/dependencies-libc%20%2B%20pthreads-brightgreen)
![Tests](https://img.shields.io/badge/test%20suites-16-success)

Rather than modeling OS concepts in isolation, **MiniKernel** implements the full vertical stack: a dual-mode hardware CPU with interrupts, timers, and base/limit memory protection (`hw/`), a preemptive kernel running directly on that hardware (`kernel/`), an interactive kernel shell (`minishell`), and an automated verification suite covering every subsystem (`tests/`).

---

## Architecture

```text
+-----------------------------------------------------------------------+
|                       Demos & Interactive Shell                       |
|            demos/demo.c   |   demos/minishell.c   |   tests/          |
+-----------------------------------------------------------------------+
|                            Kernel Subsystems                          |
|  Boot & Traps     Process & ProcOps (fork/exec/wait)     Shell        |
|  CPU Schedulers (12 policies)   |   SMP & CFS (4-core)   |  Threads   |
|  IPC (pipes, msgq, shm, sigs)   |   Sync & Deadlocks     |  Memory    |
+-----------------------------------------------------------------------+
|                         System Call Interface                         |
|           21 Syscalls (R0 = number, R1-R3 = args, R0 = ret)           |
+-----------------------------------------------------------------------+
|                     Simulated 32-Bit Hardware (hw/)                   |
|   8 Regs (R0-R7) | 16-Op ISA | 4096-Word RAM | Base/Limit MMU | IVT   |
|         User / Kernel Modes  |  Hardware Timer  |  5 Trap Vectors     |
+-----------------------------------------------------------------------+
```

---

## Key Features

### Simulated Hardware & Boot (`hw/`, `kernel/boot.c`, `kernel/traps.c`)
- **Custom 32-bit ISA**: 16 instructions (`NOP`, `LDI`, `MOV`, `ADD`, `SUB`, `MUL`, `CMP`, `JMP`, `JZ`, `JNZ`, `LD`, `ST`, `SYSCALL`, `HLT`, `CLI`, `STI`) and 8 general-purpose registers (`R0`–`R7`) over a 4,096-word RAM space. See [NOTES.md](NOTES.md) for the full instruction encoding specification.
- **Privilege Separation & Protection**: Hardware-enforced `MODE_KERNEL` / `MODE_USER` execution, privileged instruction traps, base/limit address translation, and 5 interrupt/fault vectors (`VEC_TIMER`, `VEC_SYSCALL`, `VEC_PRIV_FAULT`, `VEC_ILLEGAL`, `VEC_MEM_FAULT`).
- **3-Stage Boot Sequence**: Runs POST (RAM check), loads the user image via the bootloader at `0x0100`, installs kernel trap handlers, arms the hardware timer, and drops into user mode.

### Process Management (`kernel/proc.[ch]`, `kernel/procops.[ch]`)
- Process table supporting up to 16 concurrent PCBs (`NEW`, `READY`, `RUNNING`, `WAITING`, `TERMINATED`) with full register, PC, flag, and address-space context switching.
- Unix-style process lifecycle syscalls: `fork`, `exec`, `wait`, `exit`, `getpid`, and `sleep`.

### CPU Scheduling & Analytics (`kernel/sched.[ch]`, `kernel/schedrun.[ch]`)
- **12 Scheduling Policies**:
  - Classic & Priority: `FCFS`, `SJF`, `SRTF`, `Priority` (non-preemptive), `Priority` (preemptive), `Priority + Aging`
  - Time-Shared & Multi-Level: `Round Robin`, `MLQ`, `MLFQ`
  - Execution Models: `Batch`, `Multiprogramming`, `Time-Sharing`
- **Built-In Telemetry**: Exact cycle-level Gantt charts, per-process waiting/turnaround/response times, CPU utilization, context-switch counts, and side-by-side policy comparison tables.

### Multi-CPU Scheduling & CFS (`kernel/smp.[ch]`)
- Discrete-time 4-core SMP scheduler supporting global and per-CPU run queues.
- Load balancing via **pull migration** (idle stealing) and periodic **push migration**, **hard & soft CPU affinity**, and a **Completely Fair Scheduler (CFS)** with `nice`-weighted virtual runtime.

### Memory Management & I/O Buffering (`kernel/mm.[ch]`)
- **Contiguous Allocation**: Fixed and variable partitioning with **First-Fit**, **Best-Fit**, and **Worst-Fit** placement, internal/external fragmentation metrics, and dynamic **memory compaction**.
- **Paging & Virtual Memory**: Configurable page size, frame pool, TLB simulation with hit/miss tracking, effective access time (EAT) modeling, and **Copy-on-Write (CoW)** `fork` address spaces.
- **I/O Buffering**: Throughput simulation comparing unbuffered, single-buffered, and double-buffered I/O pipelines, plus a bounded circular buffer implementation.

### IPC, Synchronization & Threads (`kernel/ipc.[ch]`, `kernel/sync.[ch]`, `kernel/threads.[ch]`, `kernel/sync_examples.[ch]`)
- **Inter-Process Communication**: Blocking pipes (with `PIPE_EOF`), message queues, kernel-managed shared memory segments, and POSIX-style signals (`SIGUSR1`, `SIGUSR2`, `SIGTERM`, `SIGKILL`) with custom handlers (`sigaction`/`sigreturn`).
- **Kernel Synchronization**: Blocking kernel semaphores and mutexes with **priority inheritance** to mitigate priority inversion.
- **Threading Models**: Cooperative many-to-one user-level threads (`ucontext`), preemptive one-to-one kernel threads (`pthread`), and a reusable fixed-worker thread pool.
- **Classic Concurrency Implementations**: Peterson's algorithm, atomic test-and-set spinlock, Lamport's Bakery algorithm, Bounded Producer–Consumer, Readers–Writers, and deadlock-free Dining Philosophers.

### Deadlock Handling (`kernel/deadlock.[ch]`)
- **Avoidance**: Banker's algorithm (`dl_is_safe`, `dl_request`) integrated with the kernel resource manager (`RM_AVOID`).
- **Detection & Recovery**: Wait-For Graph (WFG) and Resource Allocation Graph (RAG) cycle detection, plus a periodic kernel monitor that automatically identifies deadlocks and terminates a victim process.
- **Prevention**: Strict lock ordering (`RM_ORDERED`) and all-or-none atomic resource acquisition.

---

## Quick Start

### Prerequisites
- `gcc` (with C11 support)
- `make`
- POSIX threads (`pthread`) on Linux / Unix-like environments

### Build & Run Tests
```bash
# Build all 15 Makefile test binaries and the full system demo
make

# Execute the full test suite
make test

# Run the 16-part interactive showcase demo
make demo

# Clean build artifacts
make clean
```

### Run the Interactive Shell (`minishell`)
```bash
mkdir -p build
gcc -std=c11 -Wall -Wextra -pthread -I. demos/minishell.c \
  hw/cpu.c kernel/boot.c kernel/traps.c kernel/proc.c kernel/procops.c \
  kernel/sched.c kernel/schedrun.c kernel/ipc.c kernel/sync.c \
  kernel/deadlock.c kernel/smp.c kernel/threads.c kernel/mm.c kernel/shell.c \
  -o build/minishell

./build/minishell
```

Example session:
```text
MiniKernel shell. Type 'help'.
mk> run sum 10
  created pid 1 (sum, burst 46, priority 1, arrives at 0)
mk> run forker
  created pid 2 (forker, burst 12, priority 1, arrives at 0)
mk> sched rr
  scheduler set to RR (q=4)
mk> start
=== RR (q=4) ===
Gantt: [P1 0-4] [P2 4-8] [P3 8-12] [P1 12-16] [P2 16-19] ... [P3 97-105] [P2 105-108]
  pid  arrive  burst  prio  finish  turnaround  waiting  response
    1       0     46     1      97          97       51         0
    2       0     12     1     108         108       96         4
  average waiting 73.50, turnaround 102.50, response 2.00, CPU utilisation 100.0%, context switches 27
mk> fit best
  placement policy: best fit
mk> malloc 1 200
  P1 got 200 words at base 0
mk> mem
  memory map (1000 words): [P1 0-200] [hole 200-1000]
  free 800, holes 1, largest hole 800, external fragmentation 0
mk> quit
```

### Run Classic Synchronization Benchmarks
```bash
mkdir -p build
gcc -std=c11 -Wall -Wextra -pthread -I. tests/test_sync_examples.c kernel/sync_examples.c -o build/test_sync_examples
./build/test_sync_examples
```

---

## System Call Reference

Programs invoke the kernel via `SYSCALL` with the syscall number in `R0` and arguments in `R1`–`R3`; return values are placed in `R0`.

| Category | Syscalls |
|---|---|
| **Process Control** | `SYS_EXIT (0)`, `SYS_WRITE (1)`, `SYS_SLEEP (2)`, `SYS_GETPID (4)`, `SYS_FORK (8)`, `SYS_EXEC (9)`, `SYS_WAIT (17)` |
| **Signals** | `SYS_SIGACTION (5)`, `SYS_KILL (6)`, `SYS_SIGRETURN (7)` |
| **IPC** | `SYS_PIPE_WRITE (10)`, `SYS_PIPE_READ (11)`, `SYS_PIPE_CLOSE (12)`, `SYS_SHM_READ (13)`, `SYS_SHM_WRITE (14)`, `SYS_MSG_SEND (15)`, `SYS_MSG_RECV (16)` |
| **Synchronization** | `SYS_SEM_WAIT (20)`, `SYS_SEM_SIGNAL (21)`, `SYS_MUTEX_LOCK (22)`, `SYS_MUTEX_UNLOCK (23)` |
| **Resource Manager** | `SYS_RES_REQUEST (30)`, `SYS_RES_RELEASE (31)` |

---

## Repository Structure

```text
MiniKernel/
├── hw/                  # Simulated 32-bit CPU, ISA opcodes, IVT, timer, base/limit MMU
│   ├── isa.h
│   ├── cpu.h / cpu.c
├── kernel/              # Core OS kernel subsystems
│   ├── boot.c           # 3-stage boot sequence (POST, bootloader, kernel init)
│   ├── traps.c          # Interrupt & fault dispatch, syscall table
│   ├── proc.[ch]        # PCB table and register/memory context switching
│   ├── procops.[ch]     # fork, exec, wait implementation
│   ├── sched.[ch]       # 12 scheduling algorithms & core wait/wake primitives
│   ├── schedrun.[ch]    # Workload runner, Gantt charts, metrics & comparisons
│   ├── smp.[ch]         # Multi-CPU scheduling, load balancing, affinity, CFS
│   ├── mm.[ch]          # Fixed/variable partitioning, compaction, paging/TLB/CoW, buffering
│   ├── ipc.[ch]         # Pipes, message queues, shared memory, signals
│   ├── sync.[ch]        # Kernel semaphores, mutexes, priority inheritance
│   ├── sync_examples.[ch] # Peterson, test-and-set, Bakery, Producer-Consumer, RW, Philosophers
│   ├── deadlock.[ch]    # Banker's algorithm, WFG/RAG detection, recovery, prevention
│   ├── threads.[ch]     # User-level threads, kernel threads, worker thread pool
│   ├── shell.[ch]       # Interactive kernel command interpreter
│   ├── syscalls.h       # Syscall numbers & signal constants
│   ├── progbuild.h      # Inline bytecode builder for simulated CPU programs
│   └── kernel.h         # Shared kernel state and boot definitions
├── demos/
│   ├── demo.c           # 16-part end-to-end showcase across all subsystems
│   └── minishell.c      # Standalone interactive shell entry point
├── tests/               # 16 automated unit & integration test suites
├── Makefile
└── NOTES.md             # Low-level CPU register, memory map & ISA specification
```

---

## Test Suite

Every kernel layer has a dedicated automated test suite under `tests/`:

| Test Binary | Coverage |
|---|---|
| `test_boot` | 3-stage boot sequence, program loading, initial user-mode drop |
| `test_cpu_core` | Arithmetic, branches, memory load/store, register semantics |
| `test_privilege` | User/kernel mode isolation, privileged opcode faults, base/limit violations |
| `test_interrupts` | IVT dispatch, trap priority ordering, `CLI`/`STI` masking |
| `test_timer` | Periodic hardware timer firing and tick accounting |
| `test_procops` | `fork`, `exec`, `wait`, exit status propagation |
| `test_sched_basic` | FCFS, SJF, SRTF, Priority, and Round Robin correctness |
| `test_sched_adv` | Convoy effect, starvation/aging, MLQ, MLFQ, batch vs. time-sharing |
| `test_smp` | Global vs. per-CPU queues, push/pull migration, affinity, CFS weights |
| `test_mm` | Fixed/variable fits, compaction, paging, TLB, CoW `fork`, I/O buffering |
| `test_ipc` | Pipes (blocking & EOF), message queues, shared memory, signals |
| `test_sync` | Race conditions, semaphores, mutexes, priority inversion & inheritance |
| `test_sync_examples` | Peterson, spinlock, Bakery, Producer–Consumer, Readers–Writers, Philosophers |
| `test_deadlock` | Banker's safety/avoidance, WFG/RAG cycle detection, recovery, ordering |
| `test_threads` | Cooperative user threads, pthread mutex race demo, thread pool |
| `test_shell` | Command parsing, process execution, Gantt output, dynamic memory commands |

---

## Design Notes

- **Deterministic Cycle Accounting**: One tick equals one simulated CPU instruction, with the scheduler timer firing every tick so Gantt charts and scheduling metrics are exact and reproducible.
- **Blocking Syscalls**: Synchronization primitives (semaphores, mutexes) hand off ownership directly upon wake; blocking I/O and resource calls rewind `PC` by one instruction and retry cleanly once unblocked.
- **Hybrid Simulation Boundaries**: The instruction-level CPU is single-core with one base/limit pair per process, so shared memory is mediated by the kernel, multi-CPU/CFS scheduling runs as a discrete-time run-queue simulator, and host-level threading (`ucontext` / `pthreads`) executes natively to demonstrate real hardware races and parallelism.
- **Algorithmic Clarity**: CFS selects the minimum virtual runtime via a linear scan over active tasks (matching red-black tree scheduling order without tree boilerplate), and priority inheritance operates at a single lock level.
