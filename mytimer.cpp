/**
 * mytimer.cpp
 * 
 * Group Exercise - Lab 7
 * 
 * Description:
 *   Creates two child processes using fork():
 *     1. Parent: Prints current date/time every 3 seconds.
 *                Every 3rd printout, displays an extra message.
 *                Exits if any child finishes, and kills all children on exit.
 *     2. Child 1: Launches xclock via execv(), renamed to "myXclock".
 *     3. Child 2: Waits for Enter key, prints "Terminated." then exits.
 * 
 * Sources:
 *   - man pages: fork(2), execv(3), waitpid(2), kill(2), sleep(3), strftime(3)
 *   - https://en.cppreference.com/w/cpp/chrono
 *   - https://linux.die.net/man/3/strftime
 */

#include <iostream>
#include <string>
#include <ctime>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>
#include <cstring>
#include <cerrno>

int main() {
    // -----------------------------------------------------------------------
    // Fork Child 1: xclock renamed to myXclock
    // -----------------------------------------------------------------------
    pid_t child1_pid = fork();

    if (child1_pid < 0) {
        // fork() failed
        std::cerr << "fork() failed for child 1: " << strerror(errno) << std::endl;
        return 1;
    }

    if (child1_pid == 0) {
        // === CHILD 1 PROCESS ===
        // Use execv() to launch xclock.
        // argv[0] sets the process name shown in ps aux (i.e., "myXclock").
        // Find the path with: whereis xclock  or  which xclock
        // Common path on Ubuntu: /usr/bin/xclock

        char* args[] = {
            const_cast<char*>("myXclock"),  // argv[0] = process name shown in ps
            nullptr
        };

        // Attempt to exec xclock from the standard Ubuntu path
        execv("/usr/bin/xclock", args);

        // If execv() returns, it failed (e.g., no display in headless environments).
        // We do NOT exit here, because exiting would trigger the parent's child-death
        // detection and bring down the whole program. Instead, we sleep indefinitely
        // so the other parts of the program (parent timer, child 2 Enter-wait) can
        // still be demonstrated. In a proper X11 environment, execv() never returns.
        std::cerr << "execv() failed: " << strerror(errno)
                  << " (Is DISPLAY set? Try running with Xvfb.)" << std::endl;
        while (true) { sleep(60); }
    }

    // -----------------------------------------------------------------------
    // Fork Child 2: Wait for Enter key, then print "Terminated." and exit
    // -----------------------------------------------------------------------
    pid_t child2_pid = fork();

    if (child2_pid < 0) {
        // fork() failed; kill child 1 before exiting
        std::cerr << "fork() failed for child 2: " << strerror(errno) << std::endl;
        kill(child1_pid, SIGTERM);
        return 1;
    }

    if (child2_pid == 0) {
        // === CHILD 2 PROCESS ===
        // Wait for the user to press Enter
        std::string input;
        std::getline(std::cin, input);

        // Print the required message (with quotes) and exit
        std::cout << "\"Terminated.\"" << std::endl;
        return 0;
    }

    // -----------------------------------------------------------------------
    // PARENT PROCESS
    // Loops indefinitely, printing date/time every 3 seconds.
    // Checks after each sleep if any child has exited.
    // -----------------------------------------------------------------------

    int print_count = 0;  // Tracks how many times we've printed the date/time

    while (true) {
        // --- Print current date/time in [yyyy-mm-dd] hh:mm:ss format ---
        time_t now = time(nullptr);           // Get current time as time_t
        struct tm* local = localtime(&now);   // Convert to local time struct

        char time_buf[64];
        // Format: [yyyy-mm-dd] hh:mm:ss
        strftime(time_buf, sizeof(time_buf), "[%Y-%m-%d] %H:%M:%S", local);

        std::cout << time_buf << std::endl;
        print_count++;

        // --- Every 3rd printout, show the extra message ---
        if (print_count % 3 == 0) {
            std::cout << "\"This program has gone on for far too long. "
                      << "Close the myXclock window or press Enter on this window to exit.\""
                      << std::endl;
        }

        // --- Sleep for 3 seconds without busy-waiting ---
        // sleep() suspends the process, yielding CPU (not a busy loop)
        sleep(3);

        // --- Check if any child has finished (non-blocking) ---
        // WNOHANG: don't block if no child has exited yet
        int status;
        pid_t finished = waitpid(-1, &status, WNOHANG);

        if (finished > 0) {
            // A child has exited — kill the remaining child and exit
            std::cout << "\nA child process has ended. Terminating all children and exiting." << std::endl;

            // Kill both children (one may already be dead, so ignore errors)
            kill(child1_pid, SIGTERM);
            kill(child2_pid, SIGTERM);

            // Wait for both children to fully terminate (prevents zombies)
            waitpid(child1_pid, nullptr, 0);
            waitpid(child2_pid, nullptr, 0);

            return 0;
        }
    }

    return 0;
}
