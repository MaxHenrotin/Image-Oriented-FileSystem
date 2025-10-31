#include "error.h"
#include "imgfs.h"
#include <stdio.h>
#include <json-c/json.h>
#include <string.h>

/**
 * @brief Displays (on stdout) imgFS metadata.
 *
 * @param imgfs_file In memory structure with header and metadata.
 * @param output_mode What style to use for displaying infos.
 * @param json A pointer to a string containing the list in JSON format if output_mode is JSON.
 *      It will be dynamically allocated by the function. Ignored for other output modes.
 * @return some error code.
 */
int do_list(const struct imgfs_file* imgfs_file, enum do_list_mode output_mode, char** json)
{
    M_REQUIRE_NON_NULL(imgfs_file);
    M_REQUIRE_NON_NULL(imgfs_file->metadata);

    if (output_mode == STDOUT) {
        print_header(&(imgfs_file->header));

        // Check if database does not contain images
        if (imgfs_file->header.nb_files == 0) {
            printf("<< empty imgFS >>\n");
            return ERR_NONE;
        }

        // Iterate through the metadata
        for (uint32_t i = 0; i < imgfs_file->header.max_files; ++i) {
            if (imgfs_file->metadata[i].is_valid == NON_EMPTY) {
                print_metadata(&imgfs_file->metadata[i]);
            }
        }

        return ERR_NONE;

    } else if (output_mode == JSON) {
        // Create JSON object and array
        struct json_object *jobj = json_object_new_object();
        struct json_object *jarray = json_object_new_array();

        // Add the array to the JSON object
        json_object_object_add(jobj, "Images", jarray);

        // Iterate through the metadata and add valid img_ids to the array
        for (uint32_t i = 0; i < imgfs_file->header.max_files; ++i) {
            if (imgfs_file->metadata[i].is_valid == NON_EMPTY) {
                json_object_array_add(jarray, json_object_new_string(imgfs_file->metadata[i].img_id));
            }
        }

        // Convert JSON object to string and assign to the json parameter
        *json = strdup(json_object_to_json_string(jobj));

        // Free JSON object
        json_object_put(jobj);

        return ERR_NONE;
    } else {
        return ERR_INVALID_ARGUMENT; //wrong output mode
    }
}
