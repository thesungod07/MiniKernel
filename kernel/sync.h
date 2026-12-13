#ifndef SYNC_H
#define SYNC_H

#include "sched.h"

void sync_init(void);

int ksem_create(int initial);
int kmutex_create(void);

void sync_set_inheritance(int on);

#endif
