#pragma once
enum { TOUR_ONCE=12, TOUR_LOOP=13 };
#define TOUR_UP IO(0x30006cu)
int tour_active(void);
int tour_poll(void);
void tour_fail(void);
void tour_cancel(void);
void tour_overlay(void);
void tour_init(void);
void show_tour(unsigned button,unsigned loop);
void cpu_tour(void);
void lab_tour(unsigned id);
void game_tour(void);
void monitor_tour(void);
void tools_tour(unsigned app);
void menu_tour(void);
void classic_tour(void);
void shell_tour(void);
void run_file_lab(unsigned id);
