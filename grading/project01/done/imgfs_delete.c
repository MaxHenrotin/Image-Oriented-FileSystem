#include "error.h"
#include "imgfs.h"
#include <stdio.h>
#include <string.h>

/**
 * @brief Restore the changes made into memory.
 *
 * Effectively, if we cannot write into the disk, we need to cancel
 * the changes we have made in the file. 
 *
 * @param imgfs_file The main in-memory data structure
 * @return Some error code. 0 if no error.
 */
int restoreMemory(struct imgfs_file* imgfs_file) {
    imgfs_file->metadata->is_valid = NON_EMPTY;            
    imgfs_file->header.version--;
    imgfs_file->header.nb_files++;
    return ERR_IO;
}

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
int do_delete(const char* img_id, struct imgfs_file* imgfs_file)
{

    M_REQUIRE_NON_NULL(imgfs_file);
    M_REQUIRE_NON_NULL(img_id);

    int found = 0;
    struct img_metadata* metadatas = imgfs_file->metadata;

    // checking if there is an image reference with the same name in the metadata
    while (metadatas->img_id[0] != '\0') {                
        if (strcmp(metadatas->img_id,img_id) == 0) {
            found = 1;
            break;
        }
        metadatas++;
    }

    if (found == 0 || metadatas->is_valid == EMPTY) {
        return ERR_IMAGE_NOT_FOUND;
    }

    // update the memory by invalidating the reference
    metadatas->is_valid = EMPTY;         
    imgfs_file->header.version++;
    imgfs_file->header.nb_files--;

    if (fseek(imgfs_file->file, 0, SEEK_SET) != 0) { return restoreMemory(imgfs_file); }

    if (fwrite(&imgfs_file->header, sizeof(struct imgfs_header), 1, imgfs_file->file) != 1) { return restoreMemory(imgfs_file); }

    if (fwrite(metadatas, sizeof(struct img_metadata), 1, imgfs_file->file) != 1) { return restoreMemory(imgfs_file); }

    return ERR_NONE;

}


