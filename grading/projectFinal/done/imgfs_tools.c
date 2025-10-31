/* ** NOTE: undocumented in Doxygen
 * @file imgfs_tools.c
 * @brief implementation of several tool functions for imgFS
 *
 * @author Mia Primorac
 */

#include "imgfs.h"
#include "util.h"

#include <inttypes.h>      // for PRIxN macros
#include <openssl/sha.h>   // for SHA256_DIGEST_LENGTH
#include <stdint.h>        // for uint8_t
#include <stdio.h>         // for sprintf
#include <stdlib.h>        // for calloc
#include <string.h>        // for strcmp

/*******************************************************************
 * Human-readable SHA
 */
static void sha_to_string(const unsigned char* SHA,
                          char* sha_string)
{
    if (SHA == NULL) return;

    for (int i = 0; i < SHA256_DIGEST_LENGTH; ++i) {
        sprintf(sha_string + (2 * i), "%02x", SHA[i]);
    }

    sha_string[2 * SHA256_DIGEST_LENGTH] = '\0';
}

/*******************************************************************
 * imgFS header display.
 */
void print_header(const struct imgfs_header* header)
{
    printf("*****************************************\n\
********** IMGFS HEADER START ***********\n");
    printf("TYPE: " STR_LENGTH_FMT(MAX_IMGFS_NAME) "\
\nVERSION: %" PRIu32 "\n\
IMAGE COUNT: %" PRIu32 "\t\tMAX IMAGES: %" PRIu32 "\n\
THUMBNAIL: %" PRIu16 " x %" PRIu16 "\tSMALL: %" PRIu16 " x %" PRIu16 "\n",
           header->name, header->version, header->nb_files, header->max_files, header->resized_res[THUMB_RES * 2],
           header->resized_res[THUMB_RES * 2 + 1], header->resized_res[SMALL_RES * 2],
           header->resized_res[SMALL_RES * 2 + 1]);
    printf("*********** IMGFS HEADER END ************\n\
*****************************************\n");
}

/*******************************************************************
 * Metadata display.
 */
void print_metadata (const struct img_metadata* metadata)
{
    char sha_printable[2 * SHA256_DIGEST_LENGTH + 1];
    sha_to_string(metadata->SHA, sha_printable);

    printf("IMAGE ID: %s\nSHA: %s\nVALID: %" PRIu16 "\nUNUSED: %" PRIu16 "\n\
OFFSET ORIG. : %" PRIu64 "\t\tSIZE ORIG. : %" PRIu32 "\n\
OFFSET THUMB.: %" PRIu64 "\t\tSIZE THUMB.: %" PRIu32 "\n\
OFFSET SMALL : %" PRIu64 "\t\tSIZE SMALL : %" PRIu32 "\n\
ORIGINAL: %" PRIu32 " x %" PRIu32 "\n",
           metadata->img_id, sha_printable, metadata->is_valid, metadata->unused_16, metadata->offset[ORIG_RES],
           metadata->size[ORIG_RES], metadata->offset[THUMB_RES], metadata->size[THUMB_RES],
           metadata->offset[SMALL_RES], metadata->size[SMALL_RES], metadata->orig_res[0], metadata->orig_res[1]);
    printf("*****************************************\n");
}

/**
 * @brief Open imgFS file, read the header and all the metadata.
 *
 * @param imgfs_filename Path to the imgFS file
 * @param open_mode Mode for fopen(), eg.: "rb", "rb+", etc.
 * @param imgfs_file Structure for header, metadata and file pointer.
 */
int do_open(const char* fileName, const char* openingMode, struct imgfs_file* dataStorage)
{
    M_REQUIRE_NON_NULL(fileName);
    M_REQUIRE_NON_NULL(openingMode);
    M_REQUIRE_NON_NULL(dataStorage);

    // Open the file
    dataStorage->file = fopen(fileName, openingMode);
    if (dataStorage->file == NULL) { return ERR_IO; }

    // Read the content of the header
    size_t readBytes = fread(&(dataStorage->header), sizeof(struct imgfs_header), 1, dataStorage->file);
    if (readBytes != 1) {   
        fclose(dataStorage->file);
        return ERR_IO;
    }

    // Allocate the metada array
    dataStorage->metadata = (struct img_metadata*) calloc(dataStorage->header.max_files, sizeof(struct img_metadata));
    if (dataStorage->metadata == NULL) {
        fclose(dataStorage->file);
        return ERR_OUT_OF_MEMORY;
    }

    // Read the content of metadata
    readBytes = fread(dataStorage->metadata, sizeof(struct img_metadata), dataStorage->header.max_files, dataStorage->file);
    if (readBytes != dataStorage->header.max_files) {
        fclose(dataStorage->file);
        free(dataStorage->metadata);
        dataStorage->metadata = NULL;
        return ERR_IO;
    }


    return ERR_NONE;  
}

/**
 * @brief Do some clean-up for imgFS file handling.
 *
 * @param imgfs_file Structure for header, metadata and file pointer to be freed/closed.
 */
void do_close(struct imgfs_file* dataStorage)
{
    if (dataStorage == NULL) {
        fprintf(stderr, "Error: data storage is null\n");
    } else if (dataStorage->file == NULL) {
        free(dataStorage->metadata);
        dataStorage->metadata = NULL;
        fprintf(stderr, "Error: the file is null\n");
    } else {
        // Attempt to close the file
        if (fclose(dataStorage->file) != 0) {
            fprintf(stderr, "Error: Failed to close the file\n");
        }
        free(dataStorage->metadata);
        dataStorage->metadata = NULL;
    }
}

//provided week 10
// ======================================================================
int resolution_atoi (const char* str)
{
    if (str == NULL) return -1;

    if (!strcmp(str, "thumb") || !strcmp(str, "thumbnail")) {
        return THUMB_RES;
    } else if (!strcmp(str, "small")) {
        return SMALL_RES;
    } else if (!strcmp(str, "orig")  || !strcmp(str, "original")) {
        return ORIG_RES;
    }
    return -1;
}
