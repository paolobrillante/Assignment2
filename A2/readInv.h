/* readInv.h
 *
 * Author: <TODO: your name here>
 * Lab instructor: <TODO: Your lab instructor's name here>
 * Lecture instructor: <TODO: Your lecture instructor's name here>
 */

#ifndef readInv_h
#define readInv_h

#include <stdio.h>
#include "sharedInv.h"

/* Event byte layout (sharedInv.h doesn't define these) */
#define EV_TYPE_MASK     0x03   /* bits 0-1: IN/OUT/ADJ/ALERT */
#define EV_FLAG_BIT      0x04   /* bit 2: flagged for review  */
#define EV_RUN_BIT       0x08   /* bit 3: collapsed run       */
#define EV_RESERVED_MASK 0xF0   /* bits 4-7: must be zero     */

#define BIN_HEADER_SIZE 8       /* "INVP" + version + count(2) + flag */

typedef struct{
    Record *recs;
    size_t count;
    size_t cap;
} RecordArray;

/* Reads and checks a .bin file, storing every record in arr.
 * Returns 0 on success.
 * Returns -1 on any error (after printing a message); in that case
 * nothing is left allocated. */
int loadRecords(const char *path, RecordArray *arr);

/* Frees every record's sku and note, and the array itself. */
void freeRecords(RecordArray *arr);

/* Writes the report to out.
 * filter: IN, OUT, ADJ or ALERT to include only that type, -1 for all.
 * topN:   max number of "Top items" lines, -1 for no limit.
 * Returns 0 on success, -1 if memory ran out. */
int printReport(const RecordArray *arr, FILE *out, int filter, long topN);

#endif 
