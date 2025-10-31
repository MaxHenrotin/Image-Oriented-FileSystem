#include "error.h"
#include "imgfs.h"
#include <stdint.h>
#include "image_content.h"
#include <stdlib.h>
#include <string.h>

/**
 * @brief Reads the content of an image from a imgFS.
 *
 * @param img_id The ID of the image to be read.
 * @param resolution The desired resolution for the image read.
 * @param image_buffer Location of the image content
 * @param image_size Location of the image size variable
 * @param imgfs_file The main in-memory data structure
 * @return Some error code. 0 if no error.
 */
int do_read(const char* img_id, int resolution, char** image_buffer, uint32_t* image_size, struct imgfs_file* imgfs_file){

    //check validity of arguments
    M_REQUIRE_NON_NULL(img_id);
    M_REQUIRE_NON_NULL(image_buffer);
    M_REQUIRE_NON_NULL(image_size);
    M_REQUIRE_NON_NULL(imgfs_file);
    if(resolution < 0 || resolution >= NB_RES){ return ERR_INVALID_ARGUMENT; }
    if (strlen(img_id) > MAX_IMG_ID){ return ERR_INVALID_IMGID;}

    //find the entry in the metadata table corresponding to the supplied identifier
    uint32_t index = (uint32_t)-1;
    
    for (uint32_t i = 0; i < imgfs_file->header.max_files; ++i) {
        if(strcmp(imgfs_file->metadata[i].img_id, img_id) == 0){
            index = i;
            break;
        }
    }
    if((int)index == -1){ return ERR_IMAGE_NOT_FOUND; }

    //determine whether the image already exists in the requested resolution if not create it
    if(resolution != ORIG_RES && imgfs_file->metadata[index].size[resolution] == 0){
        int err = lazily_resize(resolution, imgfs_file, index);
        if(err != 0){ return err;}
    }

    *image_size = imgfs_file->metadata[index].size[resolution];
    
    //allocate and fill the output fields
    *image_buffer = malloc(*image_size);
    if(*image_buffer == NULL){ return ERR_OUT_OF_MEMORY; }

    //look at the image location on disk
    if(fseek(imgfs_file->file, (long)imgfs_file->metadata[index].offset[resolution], SEEK_SET) != 0){ 
        free(image_buffer);
        image_buffer = NULL;
        return ERR_IO;
    }
    
    //read the image from the disk on a buffer
    if(fread(*image_buffer, *image_size, 1, imgfs_file->file) != 1){
        free(image_buffer);
        image_buffer = NULL;
        return ERR_IO;
    }

    //image buffered is freed outside this method

    return ERR_NONE;
}
