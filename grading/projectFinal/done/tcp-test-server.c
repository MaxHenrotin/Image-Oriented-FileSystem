#include "error.h"
#include "socket_layer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>

#define BUFSIZE 1024

int handle_client(int socket) {
    char size_msg[6];       //4 char + '|' + '\0'
    memset(size_msg, 0, sizeof(size_msg));
    
    int size_len = (int)tcp_read(socket, size_msg, sizeof(size_msg) - 1);
    if (size_len == -1) {
        printf("tcp_read error for filesize\n");
        return ERR_IO;
    }
    size_msg[size_len] = '\0';
    
    size_t filesize = (size_t)atoi(size_msg);
    printf("RECEIVED a size: %zu --> %s\n", filesize, filesize < 1024 ? "accepted" : "rejected");

    if (filesize < 1024) {
        if (tcp_send(socket, "Small file", 10) < 0 ) {
            perror("erreur sending size category small\n");
            return ERR_IO;
        };
    } else {
        if (tcp_send(socket, "Large file", 10) < 0 ) {
            perror("erreur sending size category large\n");
            return ERR_IO;
        }         
        return ERR_NONE;        // size is to big --> rejected
    }

    printf("ABOUT to receive file of %zu bytes\n", filesize);

    char *file_content = (char*)malloc(filesize + strlen("<EOF>") + 1);
    if (!file_content) {
        perror("Memory allocation failed");
        return ERR_OUT_OF_MEMORY;
    }

    ssize_t file_len = tcp_read(socket, file_content, filesize + strlen("<EOF>"));
    if (file_len == -1) {
        perror("tcp_read error for file");
        free(file_content);
        file_content = NULL;
        return ERR_IO;
    }
    file_content[file_len] = '\0';

    char *eof_pos = strstr(file_content, "<EOF>");
    if (!eof_pos) {
        perror( "Invalid file content format\n");
        free(file_content);
        file_content = NULL;
        return ERR_NONE;
    }
    *eof_pos = '\0';
    printf("RECEIVED file content:\n%s\n", file_content);

    if (tcp_send(socket, "ACK", strlen("ACK")) < 0 ) {
        perror("erreur sending ACK\n");
        free(file_content);
        file_content = NULL;
        return ERR_IO;
    }

    free(file_content);
    file_content = NULL;
    return ERR_NONE;
}


int main(int argc, char *argv[]) {
    
    M_REQUIRE_NON_NULL(argv);

    if (argc < 2) { perror("Not enough args"); }
    
    int port_nbr = atoi(argv[1]);   //argv[0] is command name

    int server_socket = tcp_server_init((uint16_t)port_nbr);
    if(server_socket == ERR_IO){ perror("ERROR IO"); }

    printf("SERVER started on port %d \n", port_nbr);

    while(1){
        printf("WAITING for a size...\n");
        int client_socket = tcp_accept(server_socket);

        if(client_socket == -1){
            perror("error accepting\n");
            close(client_socket);
            return ERR_IO;
        }

        int ret = handle_client(client_socket);
        close(client_socket);
        if (ret != ERR_NONE) {
            printf("%d", ret);
            printf("\n message erreur");
            return ret;
        };

        printf("\n");
    }
    close(server_socket);
    return ERR_NONE;
} 
