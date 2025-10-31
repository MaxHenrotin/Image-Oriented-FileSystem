#include "error.h"
#include "imgfs.h"
#include <openssl/sha.h>
#include <stdint.h>
#include <string.h>
#include <sys/types.h>
#include "image_content.h"
#include "image_dedup.h"


/**
 * @brief Restore the changes made into memory.
 *
 * Effectively, if we cannot write into the disk, we need to cancel
 * the changes we have made in the file. 
 *
 * @param imgfs_file The main in-memory data structure
 * @return Some error code. 0 if no error.
 */
int restore(struct imgfs_file* imgfs_file) {
    imgfs_file->metadata->is_valid = EMPTY;            
    imgfs_file->header.version--;
    imgfs_file->header.nb_files--;
    return ERR_IO;
}


/**
 * @brief Insert image in the imgFS file
 *
 * @param buffer Pointer to the raw image content
 * @param size Image size
 * @param img_id Image ID
 * @return Some error code. 0 if no error.
 */
int do_insert(const char* image_buffer, size_t image_size, const char* img_id, struct imgfs_file* imgfs_file){

    M_REQUIRE_NON_NULL(image_buffer);
    M_REQUIRE_NON_NULL(imgfs_file);
    M_REQUIRE_NON_NULL(img_id);

    // checking preliminary conditions
    if (imgfs_file->header.nb_files >= imgfs_file->header.max_files) {return ERR_IMGFS_FULL;}
    if (strlen(img_id) > MAX_IMG_ID){ return ERR_INVALID_IMGID;}

    struct img_metadata* metadatas = imgfs_file->metadata;

    int index = -1;
    for (uint32_t i = 0; i < imgfs_file->header.max_files; ++i) {
        if (metadatas[i].is_valid == EMPTY){
            index = (int)i;
            break;
        }
    }

    // Check if there is only non_empty image
    if (index == -1) {return ERR_IMGFS_FULL;}     

    SHA256((const unsigned char*)image_buffer, image_size, metadatas[index].SHA);
    strcpy(metadatas[index].img_id, img_id);
    metadatas[index].size[ORIG_RES] = (uint32_t) image_size;  

    int ret = get_resolution(&metadatas[index].orig_res[1], &metadatas[index].orig_res[0], image_buffer, image_size);
    if (ret != ERR_NONE){
        metadatas[index].is_valid = EMPTY;
        return ret;
    }

    metadatas[index].is_valid = NON_EMPTY;
    ret = do_name_and_content_dedup(imgfs_file, (uint32_t)index);
    if (ret != ERR_NONE) {
        metadatas[index].is_valid = EMPTY;
        return ret;
    }


    // no duplicate content
    if (metadatas[index].offset[ORIG_RES] == 0) {
        if (fseek(imgfs_file->file, 0, SEEK_END) != 0) {return ERR_IO;}
        long current_offset = ftell(imgfs_file->file);
        metadatas[index].offset[ORIG_RES] = (uint64_t)current_offset;
        if (fwrite(image_buffer, image_size, 1, imgfs_file->file) != 1) {return ERR_IO;}
    }

    metadatas[index].offset[THUMB_RES] = 0;
    metadatas[index].offset[SMALL_RES] = 0;
    metadatas[index].size[THUMB_RES] = 0;
    metadatas[index].size[SMALL_RES] = 0;
    metadatas[index].unused_16 = 0;

    imgfs_file->header.nb_files++;
    imgfs_file->header.version++;

    if (fseek(imgfs_file->file, 0, SEEK_SET) != 0) { return restore(imgfs_file); }

    if (fwrite(&imgfs_file->header, sizeof(struct imgfs_header), 1, imgfs_file->file) != 1) { return restore(imgfs_file); }

    long offset = (long)((unsigned long)index * sizeof(struct img_metadata));

    if (fseek(imgfs_file->file, offset, SEEK_CUR) != 0) { return restore(imgfs_file); }

    if (fwrite(&metadatas[index], sizeof(struct img_metadata), 1, imgfs_file->file) != 1) { return restore(imgfs_file); }

    return ERR_NONE;
}
