#include "error.h"
#include "imgfs.h"
#include <stdio.h>
#include <string.h>


/**
 * @brief Deletes an image from a imgFS imgFS.
 *
 * Effectively, it only invalidates the is_valid field and updates the
 * metadata.  The raw data content is not erased, it stays where it
 * was (and  new content is always appended to the end; no garbage
 * collection).
 *
 * @param img_id The ID of the image to be deleted.
 * @param imgfs_file The main in-memory data structure
 * @return Some error code. 0 if no error.
 */
int do_delete(const char* img_id, struct imgfs_file* imgfs_file) {

    M_REQUIRE_NON_NULL(imgfs_file);
    M_REQUIRE_NON_NULL(img_id);
    M_REQUIRE_NON_NULL(imgfs_file->metadata);

    struct img_metadata* metadatas = imgfs_file->metadata;

    for (uint32_t i = 0; i < imgfs_file->header.max_files; ++i){
        if (strcmp(metadatas[i].img_id,img_id) == 0) {

            if (metadatas[i].is_valid == EMPTY){return ERR_IMAGE_NOT_FOUND;}

            metadatas[i].is_valid = EMPTY;   

            long off = sizeof(struct imgfs_header) + sizeof(struct img_metadata)*i;
            if (fseek(imgfs_file->file, off, SEEK_SET)) {return ERR_IO;}
            if (fwrite(&metadatas[i], sizeof(struct img_metadata), 1, imgfs_file->file) != 1) {return ERR_IO;}

            // update the memory by invalidating the reference
            imgfs_file->header.version++;
            imgfs_file->header.nb_files--;

            if (fseek(imgfs_file->file, 0, SEEK_SET)) {return ERR_IO;}
            if (fwrite(&imgfs_file->header, sizeof(struct imgfs_header), 1, imgfs_file->file) != 1) {return ERR_IO;}

            return ERR_NONE;
        }
    }
    // Deletion cannot be completed
    return ERR_IMAGE_NOT_FOUND;

}


