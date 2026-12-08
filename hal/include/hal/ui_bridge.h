/*
    Communication between C programs and UI through UDP
*/

#ifndef _UI_BRIDGE_H_
#define _UI_BRIDGE_H_

#include <stdbool.h>
#include <stddef.h>

// Initializes UDP sockets, addresses, and set receiving socket to non-blocking
void ui_bridge_init(void);

// Sends an action from the C program to the UDP server through port 8081
void ui_bridge_send_action(const char *action);

// Check for incoming UDP messages on port 8082 and store received action in buffer
bool ui_bridge_receive_action(char *buffer, size_t max_len);

// Closes both UDP sockets, release resources, and reset init flag
void ui_bridge_cleanup(void);

#endif
