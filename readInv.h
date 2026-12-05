/* readInv.h
 *
 * Author: Paolo Brillante
 * Lab instructor: Sajid Khan
 * Lecture instructor: Ardy RD
 */

#ifndef readInv_h
#define readInv_h

#include <stdio.h>
#include "sharedInv.h"

//event byte bits (same values as packInv.h)
#define TYPE_BITS 0x03        //bits 0-1: IN, OUT, ADJ or ALERT
#define FLAG_BIT 0x04         //bit 2: flagged for review
#define RUN_BIT 0x08          //bit 3: record holds a run of events
#define RESERVED_BITS 0xF0    //bits 4-7: must be zero

#define ALL_TYPES -1          //no -e filter

//records loaded from the .bin file, grown with realloc
typedef struct{
    Record *records;
    int count;
    int capacity;
}RecordArray;

//totals for one sku in the report
typedef struct{
    char *sku;          //points at a record's sku, not a copy
    long long net;      //IN adds, OUT takes away, ADJ as is
    long long total;    //every quantity added up (how much it moved)
}Item;

//reading the binary file
int loadRecords(FILE *in, RecordArray *arr);
int readHeader(FILE *in, unsigned int *count);
int readRecord(FILE *in, Record *rec);
int readU16(FILE *in, unsigned int *value);
int readU32(FILE *in, unsigned int *value);
int readString(FILE *in, int len, char **text);

//the array
void initArray(RecordArray *arr);
int addToArray(RecordArray *arr, Record rec);
void freeArray(RecordArray *arr);

//record helpers
int eventType(Record *rec);
int isFlagged(Record *rec);
int runCount(Record *rec);

//options
int parseType(char *text);
int parseTop(char *text);

//report
int buildItems(RecordArray *arr, int type, Item **items, int *count);
int compareSku(const void *a, const void *b);
int compareTotal(const void *a, const void *b);
int writeReport(FILE *out, RecordArray *arr, int type, int top);

#endif
