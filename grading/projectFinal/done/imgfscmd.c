/**
 * @file imgfscmd.c
 * @brief imgFS command line interpreter for imgFS core commands_mapping.
 *
 * Image Filesystem Command Line Tool
 *
 * @author Mia Primorac
 */

#include "error.h"
#include "imgfscmd_functions.h"
#include <string.h>
#include <vips/vips.h>

/*******************************************************************************
 * MAIN
 */
typedef int (*command)(int argc, char* argv[]);

typedef struct {
    const char* command_name;
    command command_function;
} command_mapping;


int main(int argc, char* argv[])
{
    M_REQUIRE_NON_NULL(argv);
    VIPS_INIT(argv[0]);

    int ret = 0;

    if (argc < 2) {
        ret = ERR_NOT_ENOUGH_ARGUMENTS;
    } else {
        command_mapping commands_mapping[] = {
            {"list", do_list_cmd},
            {"create", do_create_cmd},
            {"help", help},
            {"delete", do_delete_cmd},
            {"insert", do_insert_cmd},
            {"read",do_read_cmd}
        };

        argc--; argv++;         // skips command call name

        size_t nb_commands_mapping = sizeof(commands_mapping) / sizeof(commands_mapping[0]);  //the number of commands_mapping availabe

        int found = 0;
        for (size_t i = 0; i < nb_commands_mapping; ++i) {
            if (strcmp(argv[0], commands_mapping[i].command_name) == 0) {
                if(argc > 1) {              //for example : help has no arguments so it should not be decremented otherwise leading to a bug
                    argc--; argv++;         //skips command name
                }
                ret = commands_mapping[i].command_function(argc, argv);
                found = 1;
            }

        }

        if (!found) {ret = ERR_INVALID_COMMAND;}
    }

    if (ret) {
        fprintf(stderr, "ERROR: %s\n", ERR_MSG(ret));
        help(argc, argv);
    }
    vips_shutdown();
    return ret;
}
