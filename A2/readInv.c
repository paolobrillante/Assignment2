/* readInv.c
 *
 * Author: <TODO: your name here>
 * Lab instructor: <TODO: Your lab instructor's name here>
 * Lecture instructor: <TODO: Your lecture instructor's name here>
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>


#include "readInv.h"
#include "sharedInv.h"

//HELPERS   
static int readBytes(FILE *fp, unsigned char *buf, size_t n){
    return fread(buf, 1, n, fp) == n;
}

static long eventCount(const Record *r){
    if (r->even & EV_RUN_BIT){
        return (unsigned char)r->note[0];
    }
    return 1;
}

static void usageError(const char *msg){
    if (msg){
        fprintf(stderr, "error: %s\n", msg);
    }
    fprintf(stderr,
        "Usage: main -i <file.bin> [-o <report file>] [-e <IN|OUT|ADJ|ALERT>] [-t <N>]\n"
        "       -s and -c are only valid for .log input\n"
        "       -u prints this usage\n");
}


