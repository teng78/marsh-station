#pragma once
enum { PROGRAM_COUNT=6, GAME_FILE=6 };
const char *program_name(unsigned i);
const char *program_source(unsigned i);
int program_id(const char *base);
void launch_program(unsigned i);
void run_file_lab(unsigned i);
void console_resumed(void);
