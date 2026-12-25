#pragma once
enum { LINE=127, TOKEN_LIMIT=95, ARGS=12, STAGES=4, PIPE=4096, VARS=12, HISTORY=8 };
enum { OK=0, FILE_ERR=1, SYNTAX=2, CAPACITY=3, PIPE_ERR=4, UNKNOWN=127 };
int same(const char *a,const char *b);
unsigned len(const char *s);
void copy(void *dest,const void *src,unsigned n);
void zero(void *dest,unsigned n);
void assign(char *d,const char *s);
char *decimal(unsigned v,char *end);
void console_putc(char c,int err);
void console_clear(void);
void console_poll(void);
void shell_init(void);
void shell_key(int c);
unsigned shell_status(void);
void shell_ready(void);
void shell_fault(void);
