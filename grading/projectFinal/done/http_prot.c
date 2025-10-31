#include "http_prot.h"
#include "error.h"
#include <string.h>
#include <stdlib.h>



//**********************************
//UTILS
//**********************************

static const char* get_next_token(const char* message, const char* delimiter, struct http_string* output){
    
    const char *delim_pos = strstr(message, delimiter);
    
    // Delimiter not found, return the rest of the string
    if (delim_pos == NULL) {
        if (output != NULL) {
            output->val = message;
            output->len = strlen(message);
        }
        return "";
    }else{   //delimiter found
        if (output != NULL) {   //If output is a NULL pointer, which can be accepted, simply don't store the value.
            output->val = message;
            output->len = (size_t)(delim_pos - message);
        }
        return delim_pos + strlen(delimiter);
    }
}

static const char* http_parse_headers(const char* header_start, struct http_message* output){
    const char *end_delim = strstr(header_start, HTTP_HDR_END_DELIM);
    //*end_delim cannot be NULL (we already check that in http_parse_message)

    int token_visited = 0;
    
    while(header_start < end_delim){
        header_start = get_next_token(header_start, HTTP_HDR_KV_DELIM, &output->headers[token_visited].key);
        header_start = get_next_token(header_start, HTTP_LINE_DELIM, &output->headers[token_visited].value);
        ++token_visited;
    }
    output->num_headers = (size_t)token_visited;

    //return where the body starts
    return header_start + strlen(HTTP_LINE_DELIM);  //HTTP_HDR_END_DELIM == 2*HTTP_LINE_DELIM
}
//***************************
//END OF UTILS
//***************************



/**
 * @brief Checks whether the `message` URI starts with the provided `target_uri`.
 *
 * Returns: 1 if it does, 0 if it does not.
 *
 */
//only the prefix matter (e.g. HTTP string "https://localhost:8000/imgfs/read?res=orig&img_id=mure.jpg" matches any 
//of the C strings "https://", "https://localhost:8000/", "https://localhost:8000/imgfs", etc.; this is very simple indeed) 
int http_match_uri(const struct http_message *message, const char *target_uri){
    M_REQUIRE_NON_NULL(target_uri);
    M_REQUIRE_NON_NULL(message);
    M_REQUIRE_NON_NULL(message->uri.val);

    int bool = 0;
    int msg_len = (int)message->uri.len;
    int target_len = (int)strlen(target_uri);
    if (msg_len > target_len) {
        bool = (strncmp(message->uri.val, target_uri, (unsigned long)target_len) == 0);
    } else {
        bool = (strncmp(message->uri.val, target_uri, (unsigned long)msg_len) == 0);
    }
    return bool;
}

/**
 * @brief Compare method with verb and return 1 if they are equal, 0 otherwise
            (exactly the same idea as http_match_uri but with strcmp instead of strncmp)
 */
 //the whole string matters (e.g. HTTP string "POST" does not match C string "POS", nor "POST /localhost:8000/imgfs")
int http_match_verb(const struct http_string* method, const char* verb){
    M_REQUIRE_NON_NULL(verb);
    M_REQUIRE_NON_NULL(method);
    M_REQUIRE_NON_NULL(method->val);

    int same_lenght = strlen(verb) == method->len;
    if(same_lenght){
        return strncmp(method->val, verb, strlen(verb)) == 0;
    }

    return same_lenght;
    
}

/**
 * @brief Writes the value of parameter `name` from URL in message to buffer out.
 *
 * Return the length of the value.
 * 0 or negative return values indicate an error.
 */
int http_get_var(const struct http_string* url, const char* name, char* out, size_t out_len){
    M_REQUIRE_NON_NULL(url);
    M_REQUIRE_NON_NULL(url->val);
    M_REQUIRE_NON_NULL(name);
    M_REQUIRE_NON_NULL(out);

    // Create the search key by appending '=' to the parameter name
    size_t name_len = strlen(name);
    char key[name_len + 2]; // name + '=' + '\n'
    sprintf(key, "%s=", name);

    //add '\0' to url
    char url_n[url->len + 1];
    memcpy(url_n, url->val, url->len);
    url_n[url->len] = '\0';

    // Find the beginning of the query string
    char *query = strchr(url_n, '?');
    if (!query) {
        return 0; // Parameter not found
    }

    // Look for the key in the query string
    char *start = strstr(query + 1, key);
    if (!start) {
        return 0; // Parameter not found
    }

    start += strlen(key); // Move pointer to the start of the value

    // Find the end of the value
    char *end = strchr(start, '&');
    if (!end) {
        end = url_n + strlen(url_n); // End at the end of the URL
    }

    size_t value_len = (size_t)(end - start); //substraction of two pointers outputs a number
    if (value_len >= out_len) {
        return ERR_RUNTIME; // Output buffer too small
    }

    // Copy the value into the output buffer
    strncpy(out, start, value_len);
    out[value_len] = '\0'; // Null-terminate the output

    return (int)value_len; // Return the length of the extracted value
} 


/**
 * @brief Accepts a potentially partial TCP stream and parses an HTTP message.
 *
 * Assumes that all characters of stream that are not filled by reading are set to 0.
 *
 * Places the complete HTTP message in out.
 * Also writes the content of header "Content Length" to content_len upon parsing the header in the stream.
 * content_len can be used by the caller to allocate memory to receive the whole HTTP message.
 *
 * Returns:
 *  a negative int if there was an error
 *  0 if the message has not been received completely (partial treatment)
 *  1 if the message was fully received and parsed
 */
int http_parse_message(const char *stream, size_t bytes_received, struct http_message *out, int *content_len){
    //checking arguments
    M_REQUIRE_NON_NULL(stream);
    M_REQUIRE_NON_NULL(out);  
    M_REQUIRE_NON_NULL(content_len);

    //check the headers have been completely received
    const char *end_delim = strstr(stream, HTTP_HDR_END_DELIM);
    if(end_delim == NULL){ 
        return 0;
    }

    //parsing the first line
    const char* second_token_position = get_next_token(stream, " ", &out->method);
    const char* third_token_position = get_next_token(second_token_position, " ", &out->uri);
    struct http_string third_token;
    const char* rest_header_position = get_next_token(third_token_position, HTTP_LINE_DELIM, &third_token);
    if(strncmp(third_token.val, "HTTP/1.1", third_token.len) != 0){
        return 0;
    }

    //parse all the key-value pairs of the header
    const char* body = http_parse_headers(rest_header_position, out);
    
    //get the "Content-Length" value from the parsed header lines
    const char* key = "Content-Length";
    int key_index = 0;
    while((size_t)key_index < out->num_headers){
        if(strncmp(out->headers[key_index].key.val, key, out->headers[key_index].key.len) == 0){
            char* content_len_char = malloc(out->headers[key_index].value.len + 1);
            strncpy(content_len_char, out->headers[key_index].value.val, out->headers[key_index].value.len);   
            content_len_char[out->headers[key_index].value.len] = '\0';
            *content_len = atoi(content_len_char);
            if(*content_len != 0){
                //store the body
                out->body.val = body;
                out->body.len = (size_t)*content_len;
                if((int)(bytes_received - (unsigned int)(body-stream)) != *content_len){
                    free(content_len_char);
                    return 0;
                }
            }
            free(content_len_char);
            return 1;
        }
        ++key_index;
    }
    //no content lenght
    return 1;
}


//******************************************
//              FOR TESTS :
//******************************************
//simply call this and check if it match 1 1 1 0 1 1 0 0 1 0
void test_http_match() {
    //uri
    struct http_message message0 = {.uri = {.val = "/universal/resource/identifier", .len = strlen("/universal/resource/identifier")}};
    struct http_message message10 = {.uri = {.val = "https://localhost:8000/imgfs/read?res=orig&img_id=mure.jpg", .len = strlen("https://localhost:8000/imgfs/read?res=orig&img_id=mure.jpg")}};

    printf("Test 1: %d\n", http_match_uri(&message0, "/universal/resource/")); // Should print 1 (true)
    printf("Test 2: %d\n", http_match_uri(&message0, "/universal")); // Should print 1 (true)
    printf("Test 10: %d\n", http_match_uri(&message10, "https://localhost:8000/")); // Should print 1 (true)
    printf("Test 11: %d\n", http_match_uri(&message10, "https://localhhst:8000/")); // Should print 0 (false)

    //verb
    struct http_string message1 = {.val = "POST / HTTP/1.1", .len = 4};
    struct http_string message2 = {.val = "GET / HTTP/1.1" , .len = 3};
    struct http_string message3 = {.val = "GET / HTTP/1.1" , .len = 3};
    struct http_string message4 = {.val = "GET / HTTP/1.1" , .len = 3};
    struct http_string message5 = {.val = "https://localhost:8000/imgfs/read?res=orig&img_id=mure.jpg", .len = strlen("https://localhost:8000/imgfs/read?res=orig&img_id=mure.jpg")};

    printf("Test 1: %d\n", http_match_verb(&message1, "POST")); // Should print 1 (true)
    printf("Test 2: %d\n", http_match_verb(&message2, "GET")); // Should print 1 (true)
    printf("Test 3: %d\n", http_match_verb(&message3, "GET /")); // Should print 0 (false)
    printf("Test 4: %d\n", http_match_verb(&message4, "G")); // Should print 0 (false)
    printf("Test 5: %d\n", http_match_verb(&message5, "https://localhost:8000/imgfs/read?res=orig&img_id=mure.jpg")); // Should print 1 (true)
    printf("Test 6: %d\n", http_match_verb(&message5, "https://localhost:8000/imgfs/read?res=orig&img_id=mumu.jpg")); // Should print 0 (false)
}

void test_http_get_var() {
    char out[256];
    int ret;

    struct http_string url = {.val = "http://localhost:8000/imgfs/read?res=orig&img_id=mure.jpg", .len = strlen("http://localhost:8000/imgfs/read?res=orig&img_id=mure.jpg")};

    ret = http_get_var(&url, "res", out, sizeof(out));
    assert(ret == 4 && strcmp(out, "orig") == 0);
    printf("Test 1 passed\n");

    ret = http_get_var(&url, "img_id", out, sizeof(out));
    assert(ret == 8 && strcmp(out, "mure.jpg") == 0);
    printf("Test 2 passed\n");

    ret = http_get_var(&url, "max_files", out, sizeof(out));
    assert(ret == 0);
    printf("Test 3 passed\n");
} 
