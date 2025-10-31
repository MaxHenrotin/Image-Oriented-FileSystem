/**
 * @file imgfscmd_functions.c
 * @brief imgFS command line interpreter for imgFS core commands.
 *
 * @author Mia Primorac
 */

#include "error.h"
#include "imgfs.h"
#include "imgfscmd_functions.h"
#include "util.h"   // for _unused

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
        if (current_id == NULL || current_id[0] == '\0' || strlen(current_id) > MAX_IMG_ID + 1) {                 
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
