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

// Frees every sku, every note, and the array itself
void freeRecords(RecordArray *arr)
{
    size_t i;

    for (i = 0; i < arr->count; i++) {
        free(arr->recs[i].sku);
        free(arr->recs[i].note);
    }
    free(arr->recs);

    arr->recs  = NULL;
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
    size_t expected;
    size_t i;
    size_t newCap;
    Record *bigger;

    arr->recs  = NULL;
    arr->count = 0;
    arr->cap   = 0;

    fp = fopen(path, "rb");
    if (fp == NULL) {
        perror(path);
        return -1;
    }

    if (readBytes(fp, header, BIN_HEADER_SIZE) == 0) {
        fprintf(stderr, "%s: file too short for a header\n", path);
        fclose(fp);
        return -1;
    }

    // bytes 0-3 = "INVP", byte 4 = version, bytes 5-6 = count, byte 7 = flag
    if (memcmp(header, INVP, 4) != 0 || header[4] != VERSION || header[7] != 0) {
        fprintf(stderr, "%s: not a valid packed inventory file\n", path);
        fclose(fp);
        return -1;
    }

    expected = ((size_t)header[5] << 8) | header[6];

    for (i = 0; i < expected; i++) {

        // array full? make it twice as big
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

        if (readOneRecord(fp, &arr->recs[arr->count]) != 0) {
            fprintf(stderr, "%s: corrupt or truncated file (record %lu)\n",
                    path, (unsigned long)(i + 1));
            freeRecords(arr);
            fclose(fp);
            return -1;
        }
        arr->count++;
    }

    // nothing should be left after the last record
    if (fgetc(fp) != EOF) {
        fprintf(stderr, "%s: unexpected data after last record\n", path);
        freeRecords(arr);
        fclose(fp);
        return -1;
    }

    fclose(fp);
    return 0;
}



