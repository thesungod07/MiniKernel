#ifndef PROCOPS_H
#define PROCOPS_H

#include <stdint.h>
#include "sched.h"

void procops_init(void);

void exec_register(int id, const uint32_t *image, int nwords);
void exec_clear(void);

#endif
