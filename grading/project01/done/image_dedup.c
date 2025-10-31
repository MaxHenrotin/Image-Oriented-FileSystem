#include "error.h"
#include <stdint.h>
#include <string.h>
#include "imgfs.h"




/**
 * @brief Does image deduplication.
 *
 * @param imgfs_file The main in-memory structure
 * @param index The order number in the metadata array
 * @return Some error code. 0 if no error.
 */
int do_name_and_content_dedup(struct imgfs_file* imgfs_file, uint32_t index)
{
    M_REQUIRE_NON_NULL(imgfs_file);
    M_REQUIRE_NON_NULL(imgfs_file->file);
    M_REQUIRE_NON_NULL(imgfs_file->metadata);

    // make sure the index is correct
    if (index > imgfs_file->header.nb_files) { return ERR_IMAGE_NOT_FOUND; }

    struct img_metadata *metadata = &imgfs_file->metadata[index];

    // make sure the image exist
    if (metadata->is_valid == EMPTY) { return ERR_IMAGE_NOT_FOUND; }


    int found = 0;

    for (uint32_t i = 0; i < imgfs_file->header.nb_files; i++) {
        if (i != index) {

            struct img_metadata *current_metadata = &imgfs_file->metadata[i];

            // go to the next metadata if there is no image
            if (current_metadata->is_valid == EMPTY) { continue; }

            // ensure the database does not contains two images with the same internal identifier
            if (strcmp(metadata->img_id, current_metadata->img_id) == 0) {
                return ERR_DUPLICATE_ID;

            } else if (memcmp(metadata->SHA, current_metadata->SHA, SHA224_DIGEST_LENGTH) == 0) {
                found = 1;
                memcpy(metadata->offset,current_metadata->offset,sizeof(metadata->offset));
                memcpy(metadata->size,current_metadata->size,sizeof(metadata->size));
            }
        }
    }

    // image at position index has no duplicate content
    if (found == 0) {
        metadata->offset[ORIG_RES] = 0;
    }

    return ERR_NONE;
}
