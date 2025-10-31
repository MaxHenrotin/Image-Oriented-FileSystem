/*
 * @file http_net.c
 * @brief HTTP server layer for CS-202 project
 *
 * @author Konstantinos Prasopoulos
 */

#include <stdlib.h>
#include <stdio.h>
#include <sys/socket.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <signal.h>
#include <pthread.h>

#include "http_prot.h"
#include "http_net.h"
#include "socket_layer.h"
#include "error.h"

static int passive_socket = -1;
static EventCallback cb;

#define MK_OUR_ERR(X) \
static int our_ ## X = X

MK_OUR_ERR(ERR_NONE);
MK_OUR_ERR(ERR_INVALID_ARGUMENT);
MK_OUR_ERR(ERR_OUT_OF_MEMORY);
MK_OUR_ERR(ERR_IO);


/*******************************************************************
 * Handle connection
 */
static void *handle_connection(void *arg)
{
    //for the SIGTERM and SIGINT signals not to be intercepted (leave them to the main thread)
    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGINT );
    sigaddset(&mask, SIGTERM);
    pthread_sigmask(SIG_BLOCK, &mask, NULL);

    if (arg == NULL) return &our_ERR_INVALID_ARGUMENT;

    char* rcvbuf = (char*)malloc(MAX_HEADER_SIZE + 1);
    if (rcvbuf == NULL) {    
        return &our_ERR_OUT_OF_MEMORY;
    }

    int connexion = *(int*) arg;
    int read_so_far = 0;
    int parse = 0;
    int content_len = 0;
    int extended = 0;
    int header_len = 0;    
    
    //if tcp_read returns 0 the socket has stopped to read so we leave the loop
    while( (header_len = (int)tcp_read(connexion, rcvbuf + read_so_far, MAX_HEADER_SIZE + (size_t)(content_len - read_so_far))) > 0) {
        read_so_far += header_len;

        struct http_message out;
        parse = http_parse_message(rcvbuf, (size_t)read_so_far, &out, &content_len);
        if ( parse < 0 ) {
            close(connexion);
            free(arg);
            free(rcvbuf);
            return &our_ERR_IO; 
        }
        
        if ( parse == 0 ) {
            if (!extended && content_len > 0){
                char* new_rcvbuf = (char*)realloc(rcvbuf, MAX_HEADER_SIZE + (unsigned long)(content_len + 1));
                if (new_rcvbuf == NULL) {
                    free(rcvbuf); 
                    close(connexion);  
                    free(arg);
                    return &our_ERR_OUT_OF_MEMORY;
                }
                rcvbuf = new_rcvbuf;
                extended = 1;
                continue;       // Ensure the next read continues at the correct position
            }
        }
        if ( parse > 0 ){
            cb(&out, connexion);
            read_so_far = 0;
            content_len = 0;
            extended = 0;
        }
    }
    if (header_len == -1 ) {
        close(connexion);
        free(arg);
        free(rcvbuf);
        return &our_ERR_IO;
    }else if(header_len < 0){
        close(connexion);
        free(arg);
        free(rcvbuf);
        return &our_ERR_INVALID_ARGUMENT;
    }
    free(rcvbuf);
    close(connexion);
    free(arg);
    return &our_ERR_NONE;
}


/*******************************************************************
 * Init connection
 */
int http_init(uint16_t port, EventCallback callback)
{
    passive_socket = tcp_server_init(port);
    cb = callback;
    return passive_socket;
}

/*******************************************************************
 * Close connection
 */
void http_close(void)
{
    if (passive_socket > 0) {
        if (close(passive_socket) == -1)
            perror("close() in http_close()");
        else
            passive_socket = -1;
    }
}

/*******************************************************************
 * Receive content
 */

int http_receive(void) {
    
    //http_receive (old version)
    /*
    int socket = tcp_accept(passive_socket);
    if (socket < 0) {
        return ERR_IO;
    }
    int *result = handle_connection(&socket);
    return *result;
    */


    // make the value returned by tcp_accept() be stored on the heap;
    int* active_socket = malloc(sizeof(int));
    if (!active_socket) {
        return ERR_OUT_OF_MEMORY;
    }
    *active_socket = tcp_accept(passive_socket);
    if(*active_socket < 0){
        free(active_socket);
        return ERR_IO;
    }

    // create and initialize to PTHREAD_CREATE_DETACHED some pthread attributes
    pthread_attr_t attr;    //define thread attribute
    pthread_attr_init(&attr);   //initialise thread attribute
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);    // set the threads such that they release their resources automatically upon termination without requiring another thread to join them.

    // create a thread that will run handle_connection() with active_socket as a parameter
    pthread_t thread;
    if (pthread_create(&thread, &attr, handle_connection, (void*) active_socket) != 0) {
        close(*active_socket);
        free(active_socket); 
        active_socket = NULL;
        pthread_attr_destroy(&attr); 
        return our_ERR_IO;
    }

    //release the pthread_attr_t
    pthread_attr_destroy(&attr);
    
    return ERR_NONE; 
}

/*******************************************************************
 * Serve a file content over HTTP   //provided for week13
 */

int http_serve_file(int connection, const char* filename)
{
    M_REQUIRE_NON_NULL(filename);

    // open file
    FILE* file = fopen(filename, "r");
    if (file == NULL) {
        fprintf(stderr, "http_serve_file(): Failed to open file \"%s\"\n", filename);
        return http_reply(connection, "404 Not Found", "", "", 0);
    }

    // get its size
    fseek(file, 0, SEEK_END);
    const long pos = ftell(file);
    if (pos < 0) {
        fprintf(stderr, "http_serve_file(): Failed to tell file size of \"%s\"\n",
                filename);
        fclose(file);
        return ERR_IO;
    }
    rewind(file);
    const size_t file_size = (size_t) pos;

    // read file content
    char* const buffer = calloc(file_size + 1, 1);
    if (buffer == NULL) {
        fprintf(stderr, "http_serve_file(): Failed to allocate memory to serve \"%s\"\n", filename);
        fclose(file);
        return ERR_IO;
    }

    const size_t bytes_read = fread(buffer, 1, file_size, file);
    if (bytes_read != file_size) {
        fprintf(stderr, "http_serve_file(): Failed to read \"%s\"\n", filename);
        fclose(file);
        return ERR_IO;
    }

    // send the file
    const int  ret = http_reply(connection, HTTP_OK,
                                "Content-Type: text/html; charset=utf-8" HTTP_LINE_DELIM,
                                buffer, file_size);

    // garbage collecting
    fclose(file);
    free(buffer);
    return ret;
}

/*******************************************************************
 * Create and send HTTP reply
 */
int http_reply(int connection, const char* status, const char* headers, const char *body, size_t body_len)
{
    M_REQUIRE_NON_NULL(status);
    M_REQUIRE_NON_NULL(headers);

    size_t reference_body_len = body_len;
    size_t sizeof_body_len = 0;
    do {
        sizeof_body_len++;
        reference_body_len/=10;
    } while (reference_body_len != 0);


    if (body_len != 0 && body == NULL){return our_ERR_INVALID_ARGUMENT;}

    size_t header_len = strlen(HTTP_PROTOCOL_ID) + strlen(status) + strlen(HTTP_LINE_DELIM)+ strlen(headers) 
                    + strlen("Content-Length: ") + strlen(HTTP_HDR_END_DELIM) + sizeof_body_len;


    char* final_reply = malloc(header_len + body_len + 1);   //pour le '\0'
    if (final_reply == NULL) {
        free(final_reply);
        return ERR_OUT_OF_MEMORY;
    }

    int len = snprintf(final_reply, header_len + 1,  "%s%s%s%sContent-Length: %zu%s",
                        HTTP_PROTOCOL_ID, status, HTTP_LINE_DELIM, headers, body_len, HTTP_HDR_END_DELIM);

    // Don't copy if body_len == 0
    if (body_len > 0){
        memcpy(final_reply + header_len, body, body_len);
    }

    int ret = (int)tcp_send(connection, final_reply, header_len + body_len);
    free(final_reply);
    final_reply = NULL;

    return ((unsigned long)ret == (unsigned long)len + body_len) ? ERR_NONE : ERR_IO;
}
