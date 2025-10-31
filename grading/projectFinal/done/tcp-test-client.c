#include "error.h"
#include "socket_layer.h"
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>

#define BUFSIZE 2048

int main(int argc, char *argv[]) {
    
    //argument analysis
    M_REQUIRE_NON_NULL(argv);   

    if (argc < 3) { perror("Not enough args"); }
    
    int server_port_nbr = atoi(argv[1]);   //argv[0] is command name
    FILE *fp;
    fp = fopen(argv[2], "rb");
    if(fp == NULL){
        perror("empty file\n");
        return ERR_INVALID_ARGUMENT;
    }

    fseek(fp, 0, SEEK_END);
    long fileSize = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    if (fileSize > 2048) {
        perror("File is too large\n");
        return ERR_IO;
    }
    int s = socket(AF_INET, SOCK_STREAM,0);
    if (s == -1){ 
        perror("Socket creation failed : "); 
        return ERR_IO;
    }

    //server addr init
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_port = htons((uint16_t)server_port_nbr);
    server_addr.sin_family = AF_INET;

    //connection with server
    if ( connect(s, (struct sockaddr *) &server_addr, sizeof(server_addr)) == -1){
        close(s);
        perror("connection error : ");
        return ERR_IO;
    }

    printf("TALKING to %d\n", server_port_nbr);

    char fileSize_char[6];   //4char + "|" + '\0'
    sprintf(fileSize_char, "%ld%s", fileSize, "|");

    int byteSent = (int)tcp_send(s, fileSize_char, sizeof(fileSize_char)-1);
    if(byteSent == -1){
        perror("erreur sending size\n");
        close(s);
        return ERR_IO;
    } else if (byteSent == ERR_INVALID_ARGUMENT) {
        perror("error sending size : invalid argument\n");
        close(s);
        return ERR_INVALID_ARGUMENT;
    }

    printf("SENDING size %ld\n", fileSize);

    
    char sizeCategorie[11]; //10 char + '\0'
    
    int sizeCategories_len = (int)tcp_read(s, sizeCategorie, sizeof(sizeCategorie) - 1);
    if (sizeCategories_len == -1) {
        perror("could not read size category\n");
        close(s);
        return ERR_IO;
    }
    sizeCategorie[sizeCategories_len] = '\0';

    printf("SERVER responded: %s\n", sizeCategorie);

    if(strcmp(sizeCategorie, "Large file") == 0){
        return ERR_NONE;
    }

    printf("SENDING %s\n", argv[2]);

    char* fileContent = NULL;
    fileContent = malloc((unsigned long)fileSize + 1 + strlen("<EOF>"));

    if (fread(fileContent, (unsigned long)fileSize, 1, fp) != 1){
        free(fileContent);
        fileContent = NULL;
        perror("could not read the given file");
        close(s);
        return ERR_IO;
    }

    fileContent[fileSize] = '\0';
    strcat(fileContent, "<EOF>");

    tcp_send(s,fileContent, strlen(fileContent));

    char acknowledge[4];    //"ACK" + '/0'
    int acknowledge_len = (int)tcp_read(s, acknowledge, sizeof(acknowledge) - 1);
    if (acknowledge_len == -1){
        free(fileContent);
        fileContent = NULL;
        perror("error when reading acknowledge\n");
        close(s);
        return ERR_IO;
    }

    acknowledge[acknowledge_len] = '\0';
    if(strcmp(acknowledge, "ACK") != 0){ 
        free(fileContent);
        fileContent = NULL;
        perror("NOT accepted\n");
        close(s);
        return ERR_IO;
    }

    printf("ACCEPTED\n");

    printf("DONE\n\n");

    free(fileContent);
    fileContent = NULL;
    close(s);
    return ERR_NONE;  
}



