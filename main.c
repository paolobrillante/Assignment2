/* main.c
 *
 * Author: Paolo Brillante
 * Lab instructor: Sajid Khan
 * Lecture instructor: Ardy RD
 */

#define _POSIX_C_SOURCE 200809L    //for getopt with -std=c99

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "sharedInv.h"
#include "packInv.h"
#include "readInv.h"

void printUsage(char *prog){
    //purpose: print how to run the program
    //variables: prog - name the program was run as
    //return: nothing

    printf("Usage: %s -i <input> -o <output> [options]\n", prog);
    printf("  -i file   input file (.log or .bin)\n");
    printf("  -o file   output file (.bin for a .log input, .log for a .bin input)\n");
    printf("  -s        sort records by timestamp (.log input only)\n");
    printf("  -c        collapse identical consecutive events (.log input only)\n");
    printf("  -e type   only report IN, OUT, ADJ or ALERT events (.bin input only)\n");
    printf("  -t N      only list the top N items (.bin input only)\n");
    printf("  -u        print this message and exit\n");
}

int usageError(char *prog, char *message){
    //purpose: print an error and the usage
    //variables: prog - name the program was run as
    //           message - what was wrong
    //return: 1 (the exit status for a usage error)

    fprintf(stderr, "Error: %s\n", message);
    printUsage(prog);
    return 1;
}

int hasExtension(char *name, char *ext){
    //purpose: check if a file name ends in ext (case sensitive)
    //variables: name - the file name
    //           ext - extension with the dot, e.g. ".log"
    //           nameLen, extLen - their lengths
    //return: 1 if it does (and there is a name before it), 0 if not

    size_t nameLen = strlen(name);
    size_t extLen = strlen(ext);
    return nameLen > extLen && strcmp(name + nameLen - extLen, ext) == 0;
}

int main(int argc, char *argv[]){
    //purpose: check the command line and run packInventory or readInventory
    //variables: opt - option returned by getopt
    //           input, output - file names from -i and -o
    //           sort, collapse, help - 1 if -s / -c / -u was given
    //           type, top - arguments of -e and -t (NULL if not given)
    //           error - message for an unknown option or missing argument
    //return: 0 if the command line was valid, 1 for a usage error

    char *input = NULL;
    char *output = NULL;
    char *type = NULL;
    char *top = NULL;
    int sort = 0;
    int collapse = 0;
    int help = 0;
    int opt;
    char error[64];

    //leading ':' makes getopt return ':' for a missing argument
    opterr = 0;
    while ((opt = getopt(argc, argv, ":i:o:scue:t:")) != -1){
        if (opt == 'i'){
            input = optarg;
        }
        else if (opt == 'o'){
            output = optarg;
        }
        else if (opt == 's'){
            sort = 1;
        }
        else if (opt == 'c'){
            collapse = 1;
        }
        else if (opt == 'e'){
            type = optarg;
        }
        else if (opt == 't'){
            top = optarg;
        }
        else if (opt == 'u'){
            help = 1;
        }
        else if (opt == ':'){
            sprintf(error, "option -%c needs an argument", optopt);
            return usageError(argv[0], error);
        }
        else{
            sprintf(error, "unknown option -%c", optopt);
            return usageError(argv[0], error);
        }
    }

    if (help){
        printUsage(argv[0]);
        return 0;
    }
    if (optind < argc){
        return usageError(argv[0], "unexpected argument");
    }
    if (input == NULL){
        return usageError(argv[0], "missing required option -i");
    }
    if (output == NULL){
        return usageError(argv[0], "missing required option -o");
    }

    if (hasExtension(input, ".log")){
        if (type != NULL || top != NULL){
            return usageError(argv[0], "-e and -t can only be used with a .bin input file");
        }
        if (!hasExtension(output, ".bin")){
            return usageError(argv[0], "output must be a .bin file when the input is a .log file");
        }
        packInventory(argc, argv);
    }
    else if (hasExtension(input, ".bin")){
        if (sort || collapse){
            return usageError(argv[0], "-s and -c can only be used with a .log input file");
        }
        if (!hasExtension(output, ".log")){
            return usageError(argv[0], "output must be a .log file when the input is a .bin file");
        }
        if (type != NULL && parseType(type) == -1){
            return usageError(argv[0], "-e must be IN, OUT, ADJ or ALERT");
        }
        if (top != NULL && parseTop(top) == -1){
            return usageError(argv[0], "-t must be a whole number of 1 or more");
        }
        readInventory(argc, argv);
    }
    else{
        return usageError(argv[0], "input must be a .log or .bin file");
    }

    return 0;
}
