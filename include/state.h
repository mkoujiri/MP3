#ifndef STATE_H
#define STATE_H

enum SCREEN_STATE {
    DEFAULT = 0,
    VIEW_QUEUE = 1
};

extern enum SCREEN_STATE current_state;

#endif // STATE_H