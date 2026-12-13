#ifndef IPC_H
#define IPC_H

#include <stdint.h>
#include "sched.h"

void ipc_init(void);

int pipe_create(void);
int shm_create(int words);
int msgq_create(void);

uint32_t shm_peek(int seg, int index);

#endif
