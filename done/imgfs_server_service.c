/*
 * @file imgfs_server_services.c
 * @brief ImgFS server part, bridge between HTTP server layer and ImgFS library
 *
 * @author Konstantinos Prasopoulos
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h> 
#include <pthread.h>
#include <unistd.h>

#include "error.h"
#include "http_prot.h"
#include "util.h" 
#include "imgfs.h"
#include "http_net.h" 
#include "imgfs_server_service.h"

// Main in-memory structure for imgFS
static struct imgfs_file fs_file;
static uint16_t server_port;

pthread_mutex_t imgfs_mutex;

#define URI_ROOT "/imgfs"

/********************************************************************//**
 * Startup function. Create imgFS file and load in-memory structure.
 * Pass the imgFS file name as argv[1] and optionnaly port number as argv[2]
 ********************************************************************** */
int server_startup (int argc, char **argv)
{
    //checks to have at least one argument (which is the ImgFS file name);
    if (argc < 2) return ERR_NOT_ENOUGH_ARGUMENTS;

    pthread_mutex_init(&imgfs_mutex, NULL);

    //opens the ImgFS file (and handles errors, if any);
    const char *file_name = argv[1];
    int ret = do_open(file_name, "rb+", &fs_file);
    if (ret != ERR_NONE) { return ret;}

    print_header(&fs_file.header);    

    //handles the optional second argument: if it's a valid port number, use it; otherwise use DEFAULT_LISTENING_PORT;
    if (argc > 2) {
        server_port = atouint16(argv[2]);
        if (server_port <= 0) {  
            server_port = DEFAULT_LISTENING_PORT;
        }
    } else {
        server_port = DEFAULT_LISTENING_PORT;
    }

    //initializes the HTTP connection
    if (http_init(server_port, handle_http_message) < 0) {
        perror("Error initializing HTTP connection on port: \n");
        return ERR_IO;
    }
    
    //prints "ImgFS server started on http://localhost:" + port number, if everything was ok.
    printf("ImgFS server started on http://localhost:%d\n", server_port);

    return ERR_NONE;
}


/********************************************************************//**
 * Shutdown function. Free the structures and close the file.
 ********************************************************************** */
void server_shutdown (void)
{
    fprintf(stderr, "Shutting down...\n");
    pthread_mutex_destroy(&imgfs_mutex);
    http_close();
    do_close(&fs_file);
}


//PROVIDED IN WEEK 12
/**********************************************************************
 * Sends error message.
 ********************************************************************** */
static int reply_error_msg(int connection, int error)
{
#define ERR_MSG_SIZE 256
    char err_msg[ERR_MSG_SIZE]; // enough for any reasonable err_msg
    if (snprintf(err_msg, ERR_MSG_SIZE, "Error: %s\n", ERR_MSG(error)) < 0) {
        fprintf(stderr, "reply_error_msg(): sprintf() failed...\n");
        return ERR_RUNTIME;
    }
    return http_reply(connection, "500 Internal Server Error", "",
                      err_msg, strlen(err_msg));
}

/**********************************************************************
 * Sends 302 OK message.
 ********************************************************************** */
static int reply_302_msg(int connection)
{
    char location[ERR_MSG_SIZE];
    if (snprintf(location, ERR_MSG_SIZE, "Location: http://localhost:%d/" BASE_FILE HTTP_LINE_DELIM,
                 server_port) < 0) {
        fprintf(stderr, "reply_302_msg(): sprintf() failed...\n");
        return ERR_RUNTIME;
    }
    return http_reply(connection, "302 Found", location, "", 0);
}



int handle_list_call(struct http_message* msg, int connection) {

    char *json_output = NULL;
    int err = do_list(&fs_file, JSON, &json_output);
    if (err != ERR_NONE) {
        return err;
    }

    // Construct and send the HTTP response
    char headers[strlen("Content-Type: application/json"HTTP_LINE_DELIM) + 1];
    snprintf(headers, sizeof(headers), "Content-Type: application/json\r\n");
    int result = http_reply(connection, HTTP_OK, headers,  json_output, strlen(json_output));

    free(json_output);

    return result;
}

int handle_read_call(struct http_message* msg, int connection) {
    char res_str[strlen("THUMB_RES") + 1];  // Buffer for resolution type string
    char img_id[MAX_IMG_ID + 1];    // Buffer for image ID string
    int res;            // Resolution as integer
    char *img_data;     // Pointer to image data (allocated in do_read)
    uint32_t img_size;    // Size of the image data

    // Extract "res" parameter
    int length = http_get_var(&msg->uri, "res", res_str, strlen("THUMB") + 1);
    if (length == 0) { return ERR_NOT_ENOUGH_ARGUMENTS; } 
    if (length < 0) {return ERR_RESOLUTIONS; }

    // Extract "img_id" parameter
    length = http_get_var(&msg->uri, "img_id", img_id, MAX_IMG_ID);
    if (length == 0) { return ERR_NOT_ENOUGH_ARGUMENTS; } 
    if (length < 0) {return ERR_INVALID_ARGUMENT; }

    // Convert resolution string to integer
    res = resolution_atoi(res_str);
    if (res == -1) {
        return ERR_RESOLUTIONS;
    }

    // Call do_read to get the image data
    int ret = do_read(img_id, res, &img_data,&img_size, &fs_file);
    if (ret != 0) {
        return ERR_IMAGE_NOT_FOUND;
    }

    int result = http_reply(connection, HTTP_OK, "Content-Type: image/jpeg"HTTP_LINE_DELIM, img_data, img_size);

    // Free the image data if needed
    free(img_data);

    return result;
}

int handle_delete_call(struct http_message* msg, int connection) {

    char img_id[MAX_IMG_ID + 1];   // Buffer for image ID string
    
    // Extract "img_id" parameter
    int ret = http_get_var(&msg->uri, "img_id", img_id, MAX_IMG_ID);
    if (ret == 0) { return ERR_NOT_ENOUGH_ARGUMENTS;} 
    if (ret < 0) {return ret;}
    
    ret = do_delete(img_id, &fs_file);
    if(ret != 0){ return ret; }

    // Send HTTP response with the image data
    char response_header[strlen("Location: http:///index.html") + 1 + msg->uri.len];
    snprintf(response_header, sizeof(response_header),
             "Location: http://localhost:%d/index.html"HTTP_LINE_DELIM, server_port);

    int result = http_reply(connection, "302 Found", response_header, NULL, 0);
    
    return result;
}

int handle_insert_call(struct http_message* msg, int connection) {

    char name[MAX_IMGFS_NAME + 1];

    // Extract "name" parameter
    int ret = http_get_var(&msg->uri, "name", name, MAX_IMGFS_NAME);
    if (ret == 0) { return ERR_NOT_ENOUGH_ARGUMENTS; } 
    if (ret < 0) { return ret; }

    char* content_buffer = (char*)malloc(msg->body.len);    
    if(content_buffer == NULL){
        return ret;
    }
    memcpy(content_buffer, msg->body.val, msg->body.len);

    ret = do_insert(content_buffer, msg->body.len, name, &fs_file);
    if(ret != 0){ return ret;}

    free(content_buffer);   
    content_buffer = NULL;

    // Send HTTP response with the image data
    char response_header[strlen("Location: http:///index.html") + 1 + msg->uri.len];
    snprintf(response_header, sizeof(response_header),
             "Location: http://localhost:%d/index.html"HTTP_LINE_DELIM, server_port);

    int result = http_reply(connection, "302 Found", response_header, NULL, 0);
    
    return result;
}

/**********************************************************************
 * Simple handling of http message. TO BE UPDATED WEEK 13
 ********************************************************************** */
int handle_http_message(struct http_message* msg, int connection)
{
    M_REQUIRE_NON_NULL(msg);
    debug_printf("handle_http_message() on connection %d. URI: %.*s\n",
                 connection,
                 (int) msg->uri.len, msg->uri.val);
    
    if (http_match_verb(&msg->uri, "/") || http_match_uri(msg, "/index.html")) {
        return http_serve_file(connection, BASE_FILE);
    }

    int ret = ERR_INVALID_COMMAND;
    if (http_match_uri(msg, "/imgfs/list")) {
        pthread_mutex_lock(&imgfs_mutex);
        ret = handle_list_call(msg, connection);
        pthread_mutex_unlock(&imgfs_mutex);
        }

    if (http_match_uri(msg, "/imgfs/read")) {
        pthread_mutex_lock(&imgfs_mutex);
        ret = handle_read_call(msg, connection);
        pthread_mutex_unlock(&imgfs_mutex);
    }

    if (http_match_uri(msg, "/imgfs/delete")) {
        pthread_mutex_lock(&imgfs_mutex);
        ret = handle_delete_call(msg, connection);
        pthread_mutex_unlock(&imgfs_mutex);
    }

    if (http_match_uri(msg, "/imgfs/insert") && http_match_verb(&msg->method, "POST")) {
        pthread_mutex_lock(&imgfs_mutex);
        ret = handle_insert_call(msg, connection);
        pthread_mutex_unlock(&imgfs_mutex);
    }

    if(ret != ERR_NONE){
        return reply_error_msg(connection, ret);
    }else{
        return ERR_NONE;
    }

} 

