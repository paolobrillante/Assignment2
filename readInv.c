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

//REPORT

// Looks for sku in the list. Returns its position, or -1 if not there.
static int findSku(SkuTotals *list, int numSkus, const char *sku)
{
    int i;

    for (i = 0; i < numSkus; i++) {
        if (strcmp(list[i].sku, sku) == 0) {
            return i;
        }
    }
    return -1;
}

/* Adds a new SKU (with totals of 0) to the end of the list.
 * Makes the list bigger with realloc when it is full.
 * Returns the position of the new SKU, or -1 if out of memory. */
static int addSku(SkuTotals **list, int *numSkus, int *capSkus, const char *sku)
{
    int newCap;
    SkuTotals *bigger;

    if (*numSkus == *capSkus) {
        if (*capSkus == 0) {
            newCap = INIT_SIZE;
        } else {
            newCap = *capSkus * 2;
        }
        bigger = realloc(*list, newCap * sizeof(SkuTotals));
        if (bigger == NULL) {
            return -1;
        }
        *list = bigger;
        *capSkus = newCap;
    }

    strcpy((*list)[*numSkus].sku, sku);
    (*list)[*numSkus].net = 0;
    (*list)[*numSkus].moved = 0;
    *numSkus = *numSkus + 1;
    return *numSkus - 1;
}

static void swapTotals(SkuTotals *a, SkuTotals *b)
{
    SkuTotals temp;

    temp = *a;
    *a = *b;
    *b = temp;
}

/* Says whether a should be placed before b.
 * Returns 1 if yes, 0 if no. */
static int comesBefore(const SkuTotals *a, const SkuTotals *b, int mode)
{
    if (mode == BY_NAME) {
        return strcmp(a->sku, b->sku) < 0;
    }

    // BY_MOVED: bigger number first
    if (a->moved != b->moved) {
        return a->moved > b->moved;
    }
    // same number: A to Z
    return strcmp(a->sku, b->sku) < 0;
}

/* Splits list[low..high] around a pivot.
 * Everything that comes before the pivot ends up on its left,
 * everything else on its right.
 * Returns the final position of the pivot. */
static int partition(SkuTotals *list, int low, int high, int mode)
{
    int middle = low + (high - low) / 2;
    int i = low;     // where the next "before the pivot" item goes
    int j;

    // use the middle item as the pivot and move it to the end
    swapTotals(&list[middle], &list[high]);

    for (j = low; j < high; j++) {
        if (comesBefore(&list[j], &list[high], mode)) {
            swapTotals(&list[i], &list[j]);
            i++;
        }
    }

    // put the pivot between the two groups
    swapTotals(&list[i], &list[high]);
    return i;
}

// Quicksort: sorts list[low..high]
static void quickSort(SkuTotals *list, int low, int high, int mode)
{
    int pivotPos;

    if (low >= high) {
        return;          // 0 or 1 items: already sorted
    }

    pivotPos = partition(list, low, high, mode);
    quickSort(list, low, pivotPos - 1, mode);
    quickSort(list, pivotPos + 1, high, mode);
}

/* Writes the report to out.
 * filter: IN/OUT/ADJ/ALERT to keep only that type, -1 for all.
 * topN: most "Top items" lines to print, -1 for all.
 * Returns 0 if ok, -1 if memory ran out. */
int printReport(const RecordArray *arr, FILE *out, int filter, long topN)
{
    long total = 0;
    long alerts = 0;
    long flagged = 0;
    SkuTotals *list = NULL;
    int numSkus = 0;
    int capSkus = 0;
    int limit;
    int k;
    size_t i;

    for (i = 0; i < arr->count; i++) {
        const Record *r = &arr->recs[i];
        int type = r->even & EV_TYPE_MASK;
        long n;          // events this record stands for
        long q;          // quantity (can be negative)
        long amount;     // quantity without the sign

        // -e filter: skip other event types
        if (filter >= 0 && type != filter) {
            continue;
        }

        n = eventCount(r);
        total = total + n;
        if (type == ALERT) {
            alerts = alerts + n;
        }
        if ((r->even & EV_FLAG_BIT) != 0) {
            flagged = flagged + n;
        }

        // find this SKU, or add it
        k = findSku(list, numSkus, r->sku);
        if (k == -1) {
            k = addSku(&list, &numSkus, &capSkus, r->sku);
            if (k == -1) {
                free(list);
                return -1;
            }
        }

        // add the quantity (times n for a collapsed record)
        q = (signed char)r->quantity;
        if (q < 0) {
            amount = -q;
        } else {
            amount = q;
        }

        if (type == IN) {
            list[k].net = list[k].net + amount * n;
            list[k].moved = list[k].moved + amount * n;
        } else if (type == OUT) {
            list[k].net = list[k].net - amount * n;
            list[k].moved = list[k].moved + amount * n;
        } else {
            // ADJ keeps its sign (ALERT quantity is always 0)
            list[k].net = list[k].net + q * n;
            list[k].moved = list[k].moved + q * n;
        }
    }

    fprintf(out, "Total events: %ld\n", total);
    fprintf(out, "Alerts: %ld\n", alerts);
    fprintf(out, "Flagged: %ld\n", flagged);

    quickSort(list, 0, numSkus - 1, BY_NAME);
    fprintf(out, "Net stock:\n");
    for (k = 0; k < numSkus; k++) {
        fprintf(out, "%s %ld\n", list[k].sku, list[k].net);
    }

    quickSort(list, 0, numSkus - 1, BY_MOVED);
    fprintf(out, "Top items:\n");
    limit = numSkus;
    if (topN >= 0 && topN < numSkus) {
        limit = (int)topN;
    }
    for (k = 0; k < limit; k++) {
        fprintf(out, "%s %ld\n", list[k].sku, list[k].moved);
    }

    free(list);
    return 0;
}