#include "hal/audio.h"
#include <assert.h>     // assert()
#include <pthread.h>    // Multithreaded
#include <signal.h>     // kill() and SIGTERM
#include <stdio.h>      // snprint(f)
#include <stdlib.h>     
#include <string.h>
#include <sys/types.h>  // pid_t
#include <sys/wait.h>   // waitpid()
#include <time.h>       // timespec and nanosleep()
#include <unistd.h>     // fork(), execlp(), and _exit()

static bool is_initialized = false;
static pthread_t audio_thread;  // Stores identifier of the audio worker thread
static pthread_mutex_t audio_mutex = PTHREAD_MUTEX_INITIALIZER; // pthread lock

static volatile bool should_play = false;   // Is audio playback being requested?
static volatile bool loop_audio = false;    // Should audio repeat itself?
static volatile bool thread_active = false; // Is the worker thread active?
static bool thread_created = false;         // Is a thread created and is it joined?
static volatile pid_t child_pid = -1;
static char current_file[256] = {0};

static void sleep_ms(long ms) {
    struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
}

static void *audio_worker(void *arg) {
    (void)arg;
    while (true) {
        pthread_mutex_lock(&audio_mutex);
        bool active = should_play;  // copies should_play flag value
        bool do_loop = loop_audio;  // copies loop_audio flag value
        char path[256];
        snprintf(path, sizeof(path), "%s", current_file);   // copies file path of the file
        pthread_mutex_unlock(&audio_mutex);

        if (!active) break; // If audio is not requested, break

        pid_t pid = fork(); // Create child process

        // Currently executing child process
        if (pid == 0) {
            execlp("aplay", "aplay",
                "-D", "plughw:CARD=Device,DEV=0",   // Specifically pick the sound card and plays
                "-q", path,
                (char *)NULL);
            _exit(1);   // if execlp fails, exit status 1

        // Currently executing parent process    
        } else if (pid > 0) {   
            pthread_mutex_lock(&audio_mutex);
            child_pid = pid;    // Parent copies the child's PID to be terminated later
            pthread_mutex_unlock(&audio_mutex);

            int status = 0;
            waitpid(pid, &status, 0);   // waits while child process is executing sound file
                                        // and blocks until child is terminated

            pthread_mutex_lock(&audio_mutex);
            child_pid = -1; // No more child is being tracked
            if (!do_loop) { // If there is no loop...
                should_play = false;    // Stop playing
            }
            pthread_mutex_unlock(&audio_mutex);

        // Currently executing failed process creation    
        } else {
            break;
        }

        sleep_ms(100);
    }

    pthread_mutex_lock(&audio_mutex);
    thread_active = false;  
    pthread_mutex_unlock(&audio_mutex);
    return NULL;
}

void audio_init(void) { // Initializer

    assert(!is_initialized);

    // Set everything to false
    should_play = false;
    thread_active = false;
    thread_created = false;

    child_pid = -1; // Set to a placeholder

    is_initialized = true;
}

void audio_play_file(const char *wav_path, bool loop) {
    assert(is_initialized);
    if (!wav_path) return;  // No wav path found

    audio_stop();   // Stop any audio that 

    pthread_mutex_lock(&audio_mutex);
    snprintf(current_file, sizeof(current_file), "%s", wav_path);
    loop_audio = loop;  // Sets to whether there should be a loop or not
    should_play = true;
    thread_active = true;
    thread_created = true;
    pthread_mutex_unlock(&audio_mutex);


    // &audio_thread stores the new thread's identifier
    // NULL: default arguments
    // audio_worker: pass a point to the function that the new thread will execute
    // NULL: no argument passed to audio_worker as it accepts audio_worker(void *arg)
    if (pthread_create(&audio_thread, NULL, audio_worker, NULL) != 0) {
        pthread_mutex_lock(&audio_mutex);
        should_play = false;
        thread_active = false;
        thread_created = false;
        pthread_mutex_unlock(&audio_mutex);
    }
}

void audio_stop(void) {
    assert(is_initialized);
    pthread_mutex_lock(&audio_mutex);
    should_play = false;    // Audio should be stopped
    loop_audio = false;     // No loop
    pid_t pid_to_kill = child_pid;      // Set the specified id to be killed
    bool need_join = thread_created;    // Copies flag of thread_created
    thread_created = false;
    pthread_mutex_unlock(&audio_mutex);

    if (pid_to_kill > 0) {  // Focused on terminating child pid
        kill(pid_to_kill, SIGTERM); // Kill child pid
    }
    if (need_join) {    // If a worker thread is still running
        pthread_join(audio_thread, NULL);   // Waits until audio_thread is finished executing
    }
}

bool audio_is_playing(void) {
    assert(is_initialized);
    pthread_mutex_lock(&audio_mutex);

    // If either audio playback is being requested
    // or a working thread is active
    bool playing = should_play || thread_active;    
          
    pthread_mutex_unlock(&audio_mutex);
    return playing;
}

// Cleanup
void audio_cleanup(void) {
    assert(is_initialized);
    audio_stop();
    is_initialized = false;
}
