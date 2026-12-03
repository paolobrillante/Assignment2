/* readInv.c
 *
 * Author: Paolo Brillante
 * Lab instructor: Sajid Khan
 * Lecture instructor: Ardy RD
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "readInv.h"
#include "sharedInv.h"

// which order to sort in
#define BY_NAME  0     // A to Z by SKU
#define BY_MOVED 1     // biggest "moved" first, ties A to Z

// the combined totals for one SKU, built up from all of its events
typedef struct {
    char sku[MAX_SKU_LEN + 1];
    long net;      // IN adds, OUT subtracts, ADJ as is
    long moved;    // IN + OUT + ADJ (45 + 10 - 2 = 53 in the spec)
} SkuTotals;

//HELPERS

static int readBytes(FILE *fp, unsigned char *buf, size_t n){
    return fread(buf, 1, n, fp) == n;
}

// how many events one record stands for
static long eventCount(const Record *r){
    if (r->even & EV_RUN_BIT){
        return (unsigned char)r->note[0];
    }
    return 1;
}

//READING

/* Reads ONE record from the file into r.
 * Returns 0 if it worked, -1 if anything went wrong.
 * If it returns -1, nothing is left allocated. */
static int readOneRecord(FILE *fp, Record *r)
{
    unsigned char header[7];   // 4 timestamp + 1 event + 1 quantity + 1 sku length
    unsigned char eventByte;
    unsigned char noteLen;
    unsigned int  skuLen;
    unsigned int  timestamp;
    char *sku;
    char *note;

    // STEP 1: read the 7 fixed bytes
    if (readBytes(fp, header, 7) == 0) {
        return -1;
    }

    // STEP 2: get the values (the file is big-endian)
    timestamp = ((unsigned int)header[0] << 24) |
                ((unsigned int)header[1] << 16) |
                ((unsigned int)header[2] << 8)  |
                 (unsigned int)header[3];
    eventByte = header[4];
    skuLen    = header[6];

    // STEP 3: check the values before using them
    if ((eventByte & EV_RESERVED_MASK) != 0) {
        return -1;
    }
    if (skuLen < 1 || skuLen > MAX_SKU_LEN) {
        return -1;
    }

    // STEP 4: read the SKU (+1 for the '\0')
    sku = malloc(skuLen + 1);
    if (sku == NULL) {
        return -1;
    }
    if (readBytes(fp, (unsigned char *)sku, skuLen) == 0) {
        free(sku);
        return -1;
    }
    sku[skuLen] = '\0';

    // STEP 5: read the note length, then the note
    if (readBytes(fp, &noteLen, 1) == 0) {
        free(sku);
        return -1;
    }
    note = malloc((size_t)noteLen + 1);
    if (note == NULL) {
        free(sku);
        return -1;
    }
    if (noteLen > 0 && readBytes(fp, (unsigned char *)note, noteLen) == 0) {
        free(sku);
        free(note);
        return -1;
    }
    note[noteLen] = '\0';

    // STEP 6: a collapsed record needs a count of at least 1
    if ((eventByte & EV_RUN_BIT) != 0) {
        if (noteLen < 1 || (unsigned char)note[0] < 1) {
            free(sku);
            free(note);
            return -1;
        }
    }

    // STEP 7: all good, fill in the record
    r->timestamp = timestamp;
    r->even      = eventByte;
    r->quantity  = (char)header[5];
    r->sku       = sku;
    r->note      = note;
    return 0;
}

