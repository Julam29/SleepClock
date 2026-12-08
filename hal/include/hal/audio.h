/*
    Determines the state of the audio.
    Functions to play .wav files, stop playback, and get current state of playback
*/

#ifndef _AUDIO_H_
#define _AUDIO_H_

#include <stdbool.h>

// Initializer and sets all states to false at this stage
void audio_init(void);

// Play a specific .wav file
void audio_play_file(const char *wav_path, bool loop);

// Set flags to false and terminate child PID
void audio_stop(void);

// Return the state at which an audio playback is requested or a worker thread is active
bool audio_is_playing(void);

// Stops audio and resets initialization flag
void audio_cleanup(void);

#endif
