/*
 * @file imgfs_server.c
 * @brief ImgFS server part, main
 *
 * @author Konstantinos Prasopoulos
 */

#include "error.h"
#include "util.h"
#include "http_net.h"
#include "imgfs_server_service.h"

#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <stdlib.h> // abort()
#include <vips/vips.h>

/********************************************************************/
static void signal_handler(int sig_num _unused)
{
    server_shutdown();
    exit(0);
}

/********************************************************************/
static void set_signal_handler(void)
{
    struct sigaction action;
    if (sigemptyset(&action.sa_mask) == -1) {
        perror("sigemptyset() in set_signal_handler()");
        abort();
    }
    action.sa_handler = signal_handler;
    action.sa_flags   = 0;
    if ((sigaction(SIGINT,  &action, NULL) < 0) ||
        (sigaction(SIGTERM,  &action, NULL) < 0)) {
        perror("sigaction() in set_signal_handler()");
        abort();
    }
}

/********************************************************************/

int main (int argc, char *argv[])
{
    VIPS_INIT(argv[0]);
    // Set signal handlers
    set_signal_handler();

    // Start the server
    if (server_startup(argc, argv) != ERR_NONE) {
        return ERR_IO;
    }

    // Main server loop
    int result;
    while ((result = http_receive()) == ERR_NONE) {
        // Process HTTP requests
    }

    if (result != ERR_NONE) {
        perror("Error during HTTP receive: server shutdown\n");
    }

    // Shutdown the server
    vips_shutdown();
    server_shutdown();

    return ERR_NONE;
}
