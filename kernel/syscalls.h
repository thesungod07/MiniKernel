#ifndef SYSCALLS_H
#define SYSCALLS_H
#include "../hw/cpu.h"
#include "kernel.h"

enum
{
    SYS_SLEEP = 2,
    SYS_GETPID = 4,
    SYS_SIGACTION = 5,
    SYS_KILL = 6,
    SYS_SIGRETURN = 7,
    SYS_FORK = 8,
    SYS_EXEC = 9,

    SYS_PIPE_WRITE = 10,
    SYS_PIPE_READ = 11,
    SYS_PIPE_CLOSE = 12,
    SYS_SHM_READ = 13,
    SYS_SHM_WRITE = 14,
    SYS_MSG_SEND = 15,
    SYS_MSG_RECV = 16,
    SYS_WAIT = 17,

    SYS_SEM_WAIT = 20,
    SYS_SEM_SIGNAL = 21,
    SYS_MUTEX_LOCK = 22,
    SYS_MUTEX_UNLOCK = 23,

    SYS_RES_REQUEST = 30,
    SYS_RES_RELEASE = 31
};

#define SYSCALL_MAX 40
#define PIPE_EOF 0xFFFFFFFFu
#define SIGUSR1 1
#define SIGUSR2 2
#define SIGTERM 3
#define SIGKILL 9

typedef void (*syscall_fn)(cpu_t *c);
void syscall_register(unsigned num, syscall_fn fn);
#endif
