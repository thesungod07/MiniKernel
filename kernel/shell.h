#ifndef SHELL_H
#define SHELL_H

void shell_init(void);
int  shell_exec(const char *line);
void shell_loop(void);

#endif
