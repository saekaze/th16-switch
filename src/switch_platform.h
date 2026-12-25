// The libnx parts of the Switch build (switch_system.cpp), kept apart from
// the upstream code and its stand-in Windows headers.
#pragma once

#include <stddef.h>

// The console's Japanese system font (a TrueType file in memory), or false.
bool switch_shared_font(const void **data, size_t *size);
// Request an official higher handheld GPU performance profile when available.
// Logs acceptance or failure; never sets a raw overclock.
void switch_request_handheld_performance(void);
// Suspends the game while it is not in the foreground (HOME menu, sleep).
void switch_suspend_on_focus_loss(void);
// Shows a full-screen text message and returns when + is pressed. SDL's
// video must be shut down.
void switch_show_message(const char *text);
// Closes the system services opened above.
void switch_system_exit(void);
