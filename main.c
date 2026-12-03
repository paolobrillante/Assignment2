/* main.c
 * 
 * Author: Paolo Brillante
 * Lab instructor: Sajid Khan
 * Lecture instructor: Ardy RD
 */

#include <stdio.h>
#include <string.h>
#include "sharedInv.h"
#include <unistd.h>
#include "packInv.h"
#include "readInv.h"



void printUsage(char *prog){
    //purpose: print how to run the program
    //variables: prog - name the program was run as
    //return: nothing

	return 0;
}

int usageError(char *prog, char *message){
    //purpose: print an error and the usage
    //variables: prog - name the program was run as
    //           message - what was wrong
    //return: 1 (the exit status for a usage error)

	return 0;

}

int hasExtension(char *name, char *ext){
    //purpose: check if a file name ends in ext (case sensitive)
    //variables: name - the file name
    //           ext - extension with the dot, e.g. ".log"
    //           nameLen, extLen - their lengths
    //return: 1 if it does (and there is a name before it), 0 if not

	return 0;

}

int main(int argc, char *argv[]){
    //purpose: check the command line and run packInventory or readInventory
    //variables: opt - option returned by getopt
    //           input, output - file names from -i and -o
    //           sort, collapse, help - 1 if -s / -c / -u was given
    //           type, top - arguments of -e and -t (NULL if not given)
    //           error - message for an unknown option or missing argument
    //return: 0 if the command line was valid, 1 for a usage error

    return 0;
}



