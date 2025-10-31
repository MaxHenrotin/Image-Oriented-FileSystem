#include "error.h"
#include "imgfs.h"
#include <stdint.h>
#include <stdio.h>
#include <vips/vips.h>
#include <glib.h>
#include <stdlib.h>

/**
 * @brief free the two VipsImage pointers and the two buffer pointers we are using in the lazily_resize method 
 *
 * @param image1
 * @param image2
 * @param buffer1
 * @param buffer2
 */
void freeForLazily_resize(VipsImage* image1, VipsImage* image2, void* buffer1, void* buffer2){
    g_object_unref(VIPS_OBJECT(image1));
    g_object_unref(VIPS_OBJECT(image2));
    free(buffer1);
    buffer1= NULL;
    free(buffer2);
    buffer2 = NULL;
}

/**
 * @brief Calls the create_resized_img function and updates the metadata on the disk
 *
 * @param resolution
 * @param imgfs_file The main in-memory structure
 * @param index The index of the image in the metadata array
 * @return Some error code. 0 if no error.
 */
int lazily_resize(int resolution, struct imgfs_file* imgfs_file, size_t index)
{
    //check the validity of arguments
    M_REQUIRE_NON_NULL(imgfs_file);
    M_REQUIRE_NON_NULL(imgfs_file->metadata);
    M_REQUIRE_NON_NULL(imgfs_file->file);
    if(index >= imgfs_file->header.nb_files || index < 0) { return ERR_INVALID_IMGID; }
    
    //if the requested image already exists in the corresponding resolution, or if the reselution requested do not modify the image, do nothing;
    if(resolution == ORIG_RES) { return ERR_NONE; }
    if(imgfs_file->metadata[index].size[resolution] != 0) { return ERR_NONE; }

    //extract the resolution from the header
    int width = 0;
    int height = 0;
    if(resolution == THUMB_RES){
        width = imgfs_file->header.resized_res[2*THUMB_RES];
        height = imgfs_file->header.resized_res[2*(THUMB_RES) + 1];
    } else if(resolution == SMALL_RES) {
        width = imgfs_file->header.resized_res[2*SMALL_RES];
        height = imgfs_file->header.resized_res[2*(SMALL_RES) + 1];
    } else {
        return ERR_INVALID_ARGUMENT;
    }

    //initialisation of the variables we will need
    VipsImage *imageOrig = NULL;
    VipsImage *imageResized = NULL;
    void* bufferOrig = malloc(imgfs_file->metadata->size[ORIG_RES]);
    void* bufferResized = NULL; //VIPS will allocate this itself in vips_jpegsave_buffer()
    size_t sizeOfResizedImage = 0;

    //look at the Original image location on disk
    if(fseek(imgfs_file->file, (long)imgfs_file->metadata[index].offset[ORIG_RES], SEEK_SET) != 0){ 
        freeForLazily_resize(imageOrig, imageResized, bufferOrig, bufferResized);
        return ERR_IO;
    }
    //read the Original image from the disk on a buffer (in memory)
    if(fread(bufferOrig, imgfs_file->metadata->size[ORIG_RES], 1, imgfs_file->file) != 1){
        freeForLazily_resize(imageOrig, imageResized, bufferOrig, bufferResized);
        return ERR_IO;
    }
    //load the image from the buffer (in binary) to a VipsImage
    if(vips_jpegload_buffer(bufferOrig, imgfs_file->metadata[index].size[ORIG_RES], &imageOrig, NULL) != 0) {
        freeForLazily_resize(imageOrig, imageResized, bufferOrig, bufferResized);
        return ERR_IMGLIB;
    }
    //resize the VipsImage to the desired resolution
    if(vips_thumbnail_image(imageOrig, &imageResized, width,"height", height, NULL) != 0) {
        freeForLazily_resize(imageOrig, imageResized, bufferOrig, bufferResized);
        return ERR_IMGLIB;
    }
    //save the resized image on a new buffer
    if(vips_jpegsave_buffer(imageResized, &bufferResized, &sizeOfResizedImage, NULL) != 0) {
        freeForLazily_resize(imageOrig, imageResized, bufferOrig, bufferResized);
        return ERR_IMGLIB;
    }
    //look at the location of the newly resized image on disk (-> end of file)
    if(fseek(imgfs_file->file, 0, SEEK_END) != 0) {
        freeForLazily_resize(imageOrig, imageResized, bufferOrig, bufferResized);
        return ERR_IO;
    }
    uint64_t positionInFile = (uint64_t)ftell(imgfs_file->file);    //needed for the metadata update
    //write the resized image from the buffer to the disk
    if(fwrite(bufferResized, sizeOfResizedImage, 1, imgfs_file->file) != 1) {
        freeForLazily_resize(imageOrig, imageResized, bufferOrig, bufferResized);
        return ERR_IO;
    }

    freeForLazily_resize(imageOrig, imageResized, bufferOrig, bufferResized);

    //update metadata and write it on disk
    imgfs_file->metadata[index].size[resolution] = (uint32_t)sizeOfResizedImage;
    imgfs_file->metadata[index].offset[resolution] = positionInFile;
    fseek(imgfs_file->file, sizeof(struct imgfs_header) + (unsigned)index * sizeof(struct img_metadata), SEEK_SET);
    fwrite(&imgfs_file->metadata[index], sizeof(struct img_metadata), 1, imgfs_file->file);
    
    //not the role of this method to update the header

    return ERR_NONE;
}

