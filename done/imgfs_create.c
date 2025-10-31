#include "error.h"
#include "imgfs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief Creates the imgFS called imgfs_filename. Writes the header and the
 *        preallocated empty metadata array to imgFS file.
 *
 * @param imgfs_filename Path to the imgFS file
 * @param imgfs_file In memory structure with header and metadata.
 */
int do_create(const char* imgfs_filename, struct imgfs_file* imgfs_file)
{
    //check the validity of arguments
    M_REQUIRE_NON_NULL(imgfs_filename);
    M_REQUIRE_NON_NULL(imgfs_file);

    //create and open the file in writing mode
    imgfs_file->file = fopen(imgfs_filename, "wb");
    if (imgfs_file->file == NULL) { return ERR_IO; }

    //initializing *metadata of the received imgfs_file structure
    imgfs_file->metadata = (struct img_metadata*) calloc(imgfs_file->header.max_files, sizeof(struct img_metadata));
    if (imgfs_file->metadata == NULL) { 
        fclose(imgfs_file->file);
        return ERR_OUT_OF_MEMORY; }

    //finish initializing header of the received imgfs_file structure
    strcpy(imgfs_file->header.name, CAT_TXT);
    imgfs_file->header.version = 0;
    imgfs_file->header.nb_files = 0;
    imgfs_file->header.unused_32 = 0;
    imgfs_file->header.unused_64 = 0;

    //write to file (on disk) : first header then metadata
    size_t nb_header = fwrite(&(imgfs_file->header), sizeof(struct imgfs_header), 1, imgfs_file->file);
    if (nb_header != 1) { return ERR_IO; }
    size_t nb_metadata = fwrite(imgfs_file->metadata, sizeof(struct img_metadata), imgfs_file->header.max_files, imgfs_file->file);
    if (nb_metadata != imgfs_file->header.max_files){ return ERR_IO; }

    printf("%zu item(s) written\n", nb_header + nb_metadata);

    return ERR_NONE;
}
