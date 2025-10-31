#include <stddef.h> // size_t
#include <stdint.h> // uint16_t
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h> // ssize_t
#include <arpa/inet.h>
#include <unistd.h>
#include "error.h"


#define LISTEN_BACKLOG 50

int tcp_server_init(uint16_t port){

    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s == -1){ 
        perror("Socket creation failed"); 
        return ERR_IO;
        }

    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_port = htons(port);
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_family = AF_INET;

    if ( bind(s, (struct sockaddr *) &server_addr, sizeof(server_addr)) == -1 ) {
        close(s);
        perror("Binding failed");
        return ERR_IO;
    };

    if ( listen(s, LISTEN_BACKLOG) == -1 ) {
        close(s);
        perror("Listenning failed");
        return ERR_IO;
    }

    return s;
}

/**
 * @brief Blocking call that accepts a new TCP connection
 */
int tcp_accept(int passive_socket){

    return accept(passive_socket, NULL, NULL);

}


/**
 * @brief Blocking call that reads the active socket once and stores the output in buf
 */
ssize_t tcp_read(int active_socket, char* buf, size_t buflen){
    M_REQUIRE_NON_NULL(buf);
    return recv(active_socket, buf, buflen,0);
}

ssize_t tcp_send(int active_socket, const char* response, size_t response_len){
    M_REQUIRE_NON_NULL(response);
    return send(active_socket, response, response_len, 0);
}
