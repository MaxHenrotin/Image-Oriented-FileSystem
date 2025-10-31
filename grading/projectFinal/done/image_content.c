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
    
    //if the requested image already exists in the corresponding resolution, or if the resolution requested do not modify the image, do nothing;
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
    VipsImage *imageOrig = vips_image_new();
    VipsImage *imageResized = vips_image_new();

    void* bufferOrig = malloc(imgfs_file->metadata[index].size[ORIG_RES]);
    if(bufferOrig == NULL){ return ERR_OUT_OF_MEMORY; }
    void* bufferResized = NULL; //VIPS will allocate this itself in vips_jpegsave_buffer()
    size_t sizeOfResizedImage = 0;

    //look at the Original image location on disk
    if(fseek(imgfs_file->file, (long)imgfs_file->metadata[index].offset[ORIG_RES], SEEK_SET) != 0){ 
        freeForLazily_resize(imageOrig, imageResized, bufferOrig, bufferResized);
        return ERR_IO;
    }
    //read the Original image from the disk on a buffer (in memory)
    if(fread(bufferOrig, imgfs_file->metadata[index].size[ORIG_RES], 1, imgfs_file->file) != 1){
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
    int ret = fseek(imgfs_file->file, sizeof(struct imgfs_header) + (unsigned)index * sizeof(struct img_metadata), SEEK_SET);
    if(ret != 0){ return ERR_IO; }
    ret = (int)fwrite(&imgfs_file->metadata[index], sizeof(struct img_metadata), 1, imgfs_file->file);
    if(ret != 1){ return ERR_IO; }
    
    return ERR_NONE;
}

//provided week 10
// ======================================================================
int get_resolution(uint32_t *height, uint32_t *width,
                   const char *image_buffer, size_t image_size)
{
    M_REQUIRE_NON_NULL(height);
    M_REQUIRE_NON_NULL(width);
    M_REQUIRE_NON_NULL(image_buffer);

    VipsImage* original = NULL;
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wcast-qual"
    const int err = vips_jpegload_buffer((void*) image_buffer, image_size,
                                         &original, NULL);
#pragma GCC diagnostic pop
    if (err != ERR_NONE) return ERR_IMGLIB;
    
    *height = (uint32_t) vips_image_get_height(original);
    *width  = (uint32_t) vips_image_get_width (original);
    
    g_object_unref(VIPS_OBJECT(original));
    return ERR_NONE;
}

