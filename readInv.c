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

//READING

/* Reads ONE record from the file into r.
 * Returns 0 if it worked, -1 if anything went wrong.
 * If it returns -1, nothing is left allocated (no memory leaks). */
 
static int readOneRecord(FILE *fp, Record *r)
{
    unsigned char header[7];   /* 4 timestamp + 1 event + 1 quantity + 1 sku length */
    unsigned char eventByte;
    unsigned char noteLen;
    unsigned int  skuLen;
    unsigned int  timestamp;
    char *sku;
    char *note;

    /* STEP 1: read the 7 fixed bytes */
    if (readBytes(fp, header, 7) == 0) {
        return -1;                          /* file ended too early */
    }

    /* STEP 2: pull the values out of those 7 bytes */
    /* The file is big-endian: the first byte is the biggest part of the number. */
    timestamp = ((unsigned int)header[0] << 24) |
                ((unsigned int)header[1] << 16) |
                ((unsigned int)header[2] << 8)  |
                 (unsigned int)header[3];
    eventByte = header[4];
    skuLen    = header[6];

    /* STEP 3: check the values BEFORE using them */
    if ((eventByte & EV_RESERVED_MASK) != 0) {
        return -1;                          /* reserved bits must be zero */
    }
    if (skuLen < 1 || skuLen > MAX_SKU_LEN) {
        return -1;                          /* SKU must be 1 to 64 bytes */
    }

    /* STEP 4: read the SKU (+1 byte of space for the '\0' that ends a C string) */
    sku = malloc(skuLen + 1);
    if (sku == NULL) {
        return -1;
    }
    if (readBytes(fp, (unsigned char *)sku, skuLen) == 0) {
        free(sku);
        return -1;
    }
    sku[skuLen] = '\0';

    /* STEP 5: read the note length, then the note */
    if (readBytes(fp, &noteLen, 1) == 0) {
        free(sku);
        return -1;
    }
    note = malloc(noteLen + 1);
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

    /* STEP 6: a collapsed record stores its count in the first note byte,
     * so the note must exist and the count must be at least 1 */
    if ((eventByte & EV_RUN_BIT) != 0) {
        if (noteLen < 1 || (unsigned char)note[0] < 1) {
            free(sku);
            free(note);
            return -1;
        }
    }

    /* STEP 7: everything was valid, so fill in the record */
    r->timestamp = timestamp;
    r->even      = eventByte;
    r->quantity  = (char)header[5];
    r->sku       = sku;
    r->note      = note;
    return 0;
}

/* Frees everything stored in the array, then resets it to empty.
 * Safe to call on an empty array. */
void freeRecords(RecordArray *arr)
{
    size_t i;

    /* each record owns two separate pieces of memory: sku and note */
    for (i = 0; i < arr->count; i++) {
        free(arr->recs[i].sku);
        free(arr->recs[i].note);
    }

    free(arr->recs);      /* then the array that held the records */

    arr->recs  = NULL;    /* reset so we never use freed memory by mistake */
    arr->count = 0;
    arr->cap   = 0;
}

/* Reads a whole .bin file into arr.
 * Returns 0 if it worked, -1 if anything went wrong.
 * If it returns -1, nothing is left allocated. */
int loadRecords(const char *path, RecordArray *arr)
{
    FILE *fp;
    unsigned char header[BIN_HEADER_SIZE];
    size_t expected;      /* how many records the header says there are */
    size_t i;
    size_t newCap;
    Record *bigger;

    /* start with an empty array */
    arr->recs  = NULL;
    arr->count = 0;
    arr->cap   = 0;

    /* STEP 1: open the file */
    fp = fopen(path, "rb");
    if (fp == NULL) {
        perror(path);
        return -1;
    }

    /* STEP 2: read the 8-byte header */
    if (readBytes(fp, header, BIN_HEADER_SIZE) == 0) {
        fprintf(stderr, "%s: file too short for a header\n", path);
        fclose(fp);
        return -1;
    }

    /* STEP 3: check the header
     * bytes 0-3 = "INVP", byte 4 = version, bytes 5-6 = count, byte 7 = flag */
    if (memcmp(header, INVP, 4) != 0 || header[4] != VERSION || header[7] != 0) {
        fprintf(stderr, "%s: not a valid packed inventory file\n", path);
        fclose(fp);
        return -1;
    }

    /* the count is big-endian: byte 5 is the big part, byte 6 the small part */
    expected = ((size_t)header[5] << 8) | header[6];

    /* STEP 4: read the records one at a time */
    for (i = 0; i < expected; i++) {

        /* if the array is full, make it bigger (double it) */
        if (arr->count == arr->cap) {
            if (arr->cap == 0) {
                newCap = INIT_SIZE;
            } else {
                newCap = arr->cap * 2;
            }
            bigger = realloc(arr->recs, newCap * sizeof(Record));
            if (bigger == NULL) {
                fprintf(stderr, "out of memory\n");
                freeRecords(arr);
                fclose(fp);
                return -1;
            }
            arr->recs = bigger;
            arr->cap  = newCap;
        }

        /* read the next record into the next free slot */
        if (readOneRecord(fp, &arr->recs[arr->count]) != 0) {
            fprintf(stderr, "%s: corrupt or truncated file (record %lu)\n",
                    path, (unsigned long)(i + 1));
            freeRecords(arr);
            fclose(fp);
            return -1;
        }
        arr->count++;       /* only count it once it was read successfully */
    }

    /* STEP 5: there should be nothing left after the last record */
    if (fgetc(fp) != EOF) {
        fprintf(stderr, "%s: unexpected data after last record\n", path);
        freeRecords(arr);
        fclose(fp);
        return -1;
    }

    fclose(fp);
    return 0;
}