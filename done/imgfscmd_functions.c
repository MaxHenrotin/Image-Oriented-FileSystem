/**
 * @file imgfscmd_functions.c
 * @brief imgFS command line interpreter for imgFS core commands.
 *
 * @author Mia Primorac
 */

#include "error.h"
#include "imgfs.h"
#include "imgfscmd_functions.h"
#include "util.h" 

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>

// default values
static const uint32_t default_max_files = 128;
static const uint16_t default_thumb_res =  64;
static const uint16_t default_small_res = 256;

// max values
static const uint16_t MAX_THUMB_RES = 128;
static const uint16_t MAX_SMALL_RES = 512;

/**********************************************************************
 * Displays some explanations.
 ********************************************************************** */
int help(int useless _unused, char** useless_too _unused)
{
    printf("imgfscmd [COMMAND] [ARGUMENTS]\n");
    printf("  help: displays this help.\n");
    printf("  list <imgFS_filename>: list imgFS content.\n");
    printf("  create <imgFS_filename> [options]: create a new imgFS.\n");
    printf("      options are:\n");
    printf("          -max_files <MAX_FILES>: maximum number of files.\n");
    printf("                                  default value is 128\n");
    printf("                                  maximum value is 4294967295\n");
    printf("          -thumb_res <X_RES> <Y_RES>: resolution for thumbnail images.\n");
    printf("                                  default value is 64x64\n");
    printf("                                  maximum value is 128x128\n");
    printf("          -small_res <X_RES> <Y_RES>: resolution for small images.\n");
    printf("                                  default value is 256x256\n");
    printf("                                  maximum value is 512x512\n");
    printf("  read   <imgFS_filename> <imgID> [original|orig|thumbnail|thumb|small]:\n");
    printf("      read an image from the imgFS and save it to a file.\n");
    printf("      default resolution is \"original\".\n");
    printf("  insert <imgFS_filename> <imgID> <filename>: insert a new image in the imgFS.\n");
    printf("  delete <imgFS_filename> <imgID>: delete image imgID from imgFS.\n");

    return ERR_NONE;
}

/**********************************************************************
 * Opens imgFS file and calls do_list().
 ********************************************************************** */
int do_list_cmd(int argc, char** argv)
{
    // testing requirements on argv and argc
    M_REQUIRE_NON_NULL(argv);
    if (argc < 1) {
        return ERR_NOT_ENOUGH_ARGUMENTS;
    } else if(argc > 1) {
        return ERR_INVALID_COMMAND;
    }

    struct imgfs_file imgfs_file;

    // check if the file is correctly openned in reading mode
    int ret = do_open(argv[0], "rb", &imgfs_file);  
    if (ret != ERR_NONE) { return ret; }

    // Display the valid content in the data base
    ret = do_list(&imgfs_file, STDOUT, NULL);
    //ret = do_list(&imgfs_file, JSON, NULL);   //for testing

    do_close(&imgfs_file);
    return ret;
}

/**********************************************************************
 * Prepares and calls do_create command.
********************************************************************** */
int do_create_cmd(int argc, char** argv)
{
    //check the validity of arguments
    M_REQUIRE_NON_NULL(argv);
    if (argc < 1) { return ERR_NOT_ENOUGH_ARGUMENTS; }

    struct imgfs_file imgfs_file;
    //initialize the max_files and resized_res fields of its header with the default arguments
    char* filename = argv[0];
    argc--; argv++; // skip mandatory argument (<imgFS_filename>)
    imgfs_file.header.max_files = default_max_files;
    imgfs_file.header.resized_res[2*THUMB_RES] = default_thumb_res;        
    imgfs_file.header.resized_res[2*THUMB_RES + 1] = default_thumb_res;
    imgfs_file.header.resized_res[2*SMALL_RES] = default_small_res;       
    imgfs_file.header.resized_res[2*SMALL_RES + 1] = default_small_res;

    //initialize the max_files and resized_res fields of its header with the optional arguments
    while(argc > 0) {
        int isThumbRes = 0;
        int isSmallRes = 0;
        //if the optional argument is max_files
        if (strncmp(argv[0], "-max_files", 10) == 0) {
            if(argc < 2) {  //check if there are still enough parameters
                return ERR_NOT_ENOUGH_ARGUMENTS;
            } else {
                argc--; argv++; //skip the option name
                uint32_t max_files = atouint32(argv[0]); //convert the string to an uint32_t
                argc--; argv++; //skip the max_files argument
                if(max_files == 0) {
                    return ERR_MAX_FILES;
                } else {    //initialize the desired field
                    imgfs_file.header.max_files = max_files;
                }
            }
        //if the optional argument is thumb_res or small_res
        } else if ((isThumbRes = (strncmp(argv[0], "-thumb_res", 10) == 0)) || (isSmallRes= (strncmp(argv[0], "-small_res", 10) == 0))) {
            if(argc < 3) {  //check if there are still enough parameters
                return ERR_NOT_ENOUGH_ARGUMENTS;
            } else {
                argc--; argv++; //skip the option name
                uint16_t x_res = atouint16(argv[0]); //convert the string to an uint32_t
                argc--; argv++; //skip the first argument
                uint16_t y_res = atouint16(argv[0]); //convert the string to an uint32_t
                argc--; argv++; //skip the second argument
                if(x_res == 0 || y_res == 0){ return ERR_RESOLUTIONS; }
                //initialize the desired fields
                if(isThumbRes){
                    if(x_res>MAX_THUMB_RES || y_res>MAX_THUMB_RES) {
                        return ERR_RESOLUTIONS;
                    } else { 
                        imgfs_file.header.resized_res[2*THUMB_RES] = x_res;
                        imgfs_file.header.resized_res[2*THUMB_RES + 1] = y_res;
                    }
                }else{  // if(isSmallRes)
                    if(x_res>MAX_SMALL_RES || y_res>MAX_SMALL_RES) {
                        return ERR_RESOLUTIONS;
                    } else { 
                        imgfs_file.header.resized_res[2*SMALL_RES] = x_res;
                        imgfs_file.header.resized_res[2*SMALL_RES + 1] = y_res;
                    }
                }
            }
        } else {
            return ERR_INVALID_ARGUMENT;
        }
    }

    //call to do_create method
    int ret = do_create(filename, &imgfs_file);
    do_close(&imgfs_file);
    return ret;
}

/**********************************************************************
 * Deletes an image from the imgFS.
 *********************************************************************/
int do_delete_cmd(int argc, char** argv)
{
    // testing requirements on argv and argc
    M_REQUIRE_NON_NULL(argv);
    if (argc < 2) { return ERR_NOT_ENOUGH_ARGUMENTS; }

    struct imgfs_file imgfs_file;

    // check if the file is correctly openned in reading and writing mode 
    int ret = do_open(argv[0], "rb+", &imgfs_file);
    if (ret != ERR_NONE) { return ret; }

    argc--; argv++;             // skip used argument (<imgFS_filename>)

    while (argc >= 1) {
        char* current_id = argv[0];

        // check if the current_id is valid
        if (current_id == NULL || current_id[0] == '\0' || strlen(current_id) > MAX_IMG_ID) {                 
            return ERR_INVALID_IMGID;
        }

        ret = do_delete(current_id, &imgfs_file);
        if (ret != ERR_NONE) {
            do_close(&imgfs_file);
            return ret;
        }

        argc--; argv++;         // go to the next imgID if it exists
    }

    do_close(&imgfs_file);
    return ERR_NONE;
}



static void create_name(const char* img_id, int resolution, char** new_name){

    const char* suffix = NULL;

    switch(resolution) {
        case ORIG_RES:
            suffix = "_orig";
            break;
        case SMALL_RES:
            suffix = "_small";
            break;
        case THUMB_RES:
            suffix = "_thumb";
            break;
        default:
            return;            // Unknown resolution, do nothing
    }

    // Allocate memory for the new name
    size_t new_name_len = strlen(img_id) + strlen(suffix) + strlen(".jpg") + 1; // +1 for null terminator
    *new_name = (char*) malloc(new_name_len);
    if (*new_name == NULL) {
        return;     // Memory allocation failed
    }

    // Construct the new name
    snprintf(*new_name, new_name_len, "%s%s.jpg", img_id, suffix);
}



static int write_disk_image(const char *filename, const char *image_buffer, uint32_t image_size){
    FILE *file = fopen(filename, "wb");
    if (file == NULL) { return ERR_IO; }
    size_t bytes_written = fwrite(image_buffer, sizeof(char), image_size, file);
    if (bytes_written != image_size) {
        fclose(file);
        return ERR_IO;
    }
    fclose(file);
    return ERR_NONE;
}



static int read_disk_image(const char *path, char **image_buffer, uint32_t *image_size){
    FILE *file = fopen(path, "rb");
    if (file == NULL) { return ERR_IO; }

    fseek(file, 0, SEEK_END);       // Move file pointer to end
    long file_size = ftell(file);               // Get current position, which is the file size
    fseek(file, 0, SEEK_SET);       // Reset file pointer to beginning

    // Allocate memory for image_buffer
    *image_buffer = (char *)malloc((unsigned long)file_size);   
    if (*image_buffer == NULL) {
        fclose(file);
        return ERR_OUT_OF_MEMORY;
    }

    // Read the content of the file into image_buffer
    size_t bytes_read = fread(*image_buffer, (unsigned long)file_size, 1, file);
    fclose(file);

    if (bytes_read != 1) {
        free(*image_buffer);
        return ERR_IO;
    }

    *image_size = (uint32_t)file_size;

    return ERR_NONE;
}

//provided week 10
// ======================================================================
int do_read_cmd(int argc, char **argv)
{
    M_REQUIRE_NON_NULL(argv);
    if (argc != 2 && argc != 3) return ERR_NOT_ENOUGH_ARGUMENTS;

    const char * const img_id = argv[1];

    const int resolution = (argc == 3) ? resolution_atoi(argv[2]) : ORIG_RES;
    if (resolution == -1) return ERR_RESOLUTIONS;

    struct imgfs_file myfile;
    zero_init_var(myfile);
    int error = do_open(argv[0], "rb+", &myfile);
    if (error != ERR_NONE) return error;

    char *image_buffer = NULL;
    uint32_t image_size = 0;
    error = do_read(img_id, resolution, &image_buffer, &image_size, &myfile);
    do_close(&myfile);
    if (error != ERR_NONE) {
        return error;
    }

    // Extracting to a separate image file.
    char* tmp_name = NULL;
    create_name(img_id, resolution, &tmp_name);
    if (tmp_name == NULL) return ERR_OUT_OF_MEMORY;
    error = write_disk_image(tmp_name, image_buffer, image_size);
    free(tmp_name);
    free(image_buffer);

    return error;
}

// ======================================================================
int do_insert_cmd(int argc, char **argv)
{
    M_REQUIRE_NON_NULL(argv);
    if (argc != 3) return ERR_NOT_ENOUGH_ARGUMENTS;

    struct imgfs_file myfile;
    zero_init_var(myfile);
    int error = do_open(argv[0], "rb+", &myfile);
    if (error != ERR_NONE) return error;
    char *image_buffer = NULL;
    uint32_t image_size;

    // Reads image from the disk.
    error = read_disk_image (argv[2], &image_buffer, &image_size);
    if (error != ERR_NONE) {
        do_close(&myfile);
        return error;
    }

    error = do_insert(image_buffer, image_size, argv[1], &myfile);
    free(image_buffer);
    do_close(&myfile);
    return error;
}
