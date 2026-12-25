#ifndef INPUT_ACTIONS_H
#define INPUT_ACTIONS_H

/* One foreground consumer. Zero-initialize one Input per session.
 * Each call replaces now. Consume now.edge[0..count) once before polling
 * again. Opposite directions are independent bits, not a signed axis. */
enum Direction { DIR_UP=1, DIR_DOWN=2, DIR_LEFT=4, DIR_RIGHT=8 };
enum Action { FIRE, RELOAD, PAUSE, CONFIRM, BACK, ACTIONS };
enum { INPUT_CAPACITY=8 };
enum InputFault { INPUT_OVERFLOW=2, INPUT_PROTOCOL=4, INPUT_RESYNC=8,
                  INPUT_INVALID=32, INPUT_OFF=64 };
typedef struct {
    unsigned dirs, count, fault, held,mouse;
    int turn_x,turn_y;
    unsigned char edge[INPUT_CAPACITY];
    unsigned board; /* held[2:0], make[5:3], ACC[9:8], signed X,Y rates */
} InputFrame;
typedef struct {
    unsigned presses[ACTIONS];
    unsigned peeks, pops, overflow, protocol, resync, cleared, discarded;
} InputStats;
typedef struct {
    InputFrame now;
    InputStats stats;
    unsigned down;  /* private edge-key latch, never a direction snapshot */
} Input;

/* begin/stop clear live state but retain the session's diagnostic counters. */
void input_begin(Input *s);
void input_stop(Input *s);
const InputFrame *input_tick(Input *s);
#endif
