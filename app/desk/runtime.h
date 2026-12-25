#pragma once
void c_putstr(const char *);
void c_putint(int);
void c_hex(unsigned);
void c_newline(void);
void c_poll(void);
unsigned hello(void);
unsigned fibonacci(void);
unsigned sorting(void);
unsigned crc_demo(void);
unsigned crc_repeat(unsigned);
unsigned check_isa(void);
unsigned call_isolated(unsigned (*fn)(void));
