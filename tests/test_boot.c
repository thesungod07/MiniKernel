#include <stdio.h>
#include "../kernel/kernel.h"
#include "../hw/isa.h"
static int fails;
#define CHECK(x,m) do{if(x)printf("  ok    %s\n",m);else{printf("  FAIL  %s\n",m);fails++;}}while(0)
int main(void){cpu_t c;cpu_init(&c);uint32_t image[]={LDI(0,SYS_EXIT),SYSCALL()};int rc=boot_system(&c,image,2);CHECK(rc==0,"boot sequence completes");CHECK(c.ram[USER_BASE]==image[0]&&c.ram[USER_BASE+1]==image[1],"program image loaded at USER_BASE");CHECK(c.base==USER_BASE&&c.limit==RAM_WORDS-USER_BASE,"user address space configured");CHECK(c.pc==0&&c.mode==MODE_USER,"CPU starts at user entry point in user mode");CHECK(c.timer_period==TIMER_PERIOD&&c.int_enabled,"timer and interrupts enabled");CHECK(c.ivt[VEC_TIMER]!=0&&c.ivt[VEC_SYSCALL]!=0&&c.ivt[VEC_MEM_FAULT]!=0,"interrupt vector table installed");cpu_run(&c,10);CHECK(ks.exited&&c.halted,"booted user program exits through the syscall handler");printf(fails?"\n%d FAILED\n":"\nall ok\n",fails);return fails!=0;}
