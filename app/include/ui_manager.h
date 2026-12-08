/*
    UI Manager for communication between SleepClock and the UI
    UI Bridge then handles the communication in the backend
*/

#ifndef _UI_MANAGER_H_
#define _UI_MANAGER_H_

// Initializes UI manager, resets joystick directions, and set init flag to true
void ui_manager_init(void);

// Process joystick inputs, handle incoming UDP commands, and send system status as JSON
void ui_manager_update(void);

// Simply sets init flag to false
void ui_manager_cleanup(void);

#endif
