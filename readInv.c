/* readInv.c
 *
 * Author: <TODO: your name here>
 * Lab instructor: <TODO: Your lab instructor's name here>
 * Lecture instructor: <TODO: Your lecture instructor's name here>
 */

#define _POSIX_C_SOURCE 200809L    //for getopt with -std=c99

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "readInv.h"
#include "sharedInv.h"

void readInventory(int argc, char *argv[]){
    //purpose: read the -i .bin file and write a report to the -o .log file
    //variables: opt - option returned by getopt
    //           input, output - file names from -i and -o
    //           type - event type from -e, or ALL_TYPES
    //           top - N from -t, or -1 for no limit
    //           arr - records loaded from the file
    //           in, out - the open input and output files
    //return: nothing (errors are printed to stderr)

    char *input = NULL;
    char *output = NULL;
    int type = ALL_TYPES;
    int top = -1;
    int opt;

    //main already ran getopt, so start it over
    optind = 1;
    opterr = 0;
    while ((opt = getopt(argc, argv, ":i:o:scue:t:")) != -1){
        if (opt == 'i'){
            input = optarg;
        }
        else if (opt == 'o'){
            output = optarg;
        }
        else if (opt == 'e'){
            type = parseType(optarg);
            if (type == -1){
                fprintf(stderr, "Error: -e must be IN, OUT, ADJ or ALERT\n");
                return;
            }
        }
        else if (opt == 't'){
            top = parseTop(optarg);
            if (top == -1){
                fprintf(stderr, "Error: -t must be a whole number of 1 or more\n");
                return;
            }
        }
        else if (opt == 's' || opt == 'c'){
            fprintf(stderr, "Error: -%c can only be used with a .log input file\n", opt);
            return;
        }
        else if (opt == 'u'){
            //usage is printed by main
        }
        else{
            fprintf(stderr, "Error: bad option -%c\n", optopt);
            return;
        }
    }
    if (input == NULL || output == NULL){
        fprintf(stderr, "Error: readInventory needs -i and -o\n");
        return;
    }

    FILE *in = fopen(input, "rb");
    if (in == NULL){
        fprintf(stderr, "Error: could not open %s\n", input);
        return;
    }

    //load everything first so a corrupt file never makes a report
    RecordArray arr;
    initArray(&arr);
    int ok = loadRecords(in, &arr);
    fclose(in);
    if (!ok){
        freeArray(&arr);
        return;
    }

    FILE *out = fopen(output, "w");
    if (out == NULL){
        fprintf(stderr, "Error: could not create %s\n", output);
        freeArray(&arr);
        return;
    }
    ok = writeReport(out, &arr, type, top);
    if (fclose(out) != 0){
        ok = 0;
    }
    if (!ok){
        fprintf(stderr, "Error: could not write %s\n", output);
        remove(output);
    }
    else{
        printf("Report for %d records written to %s\n", arr.count, output);
    }

    freeArray(&arr);
}

int readU16(FILE *in, unsigned int *value){
    //purpose: read 2 big-endian bytes
    //variables: in - the file
    //           value - where the number goes
    //           hi, lo - the two bytes
    //return: 1 if read, 0 if the file ended

    int hi = fgetc(in);
    int lo = fgetc(in);
    if (hi == EOF || lo == EOF){
        return 0;
    }
    *value = ((unsigned int)hi << 8) | (unsigned int)lo;
    return 1;
}

int readU32(FILE *in, unsigned int *value){
    //purpose: read 4 big-endian bytes
    //variables: in - the file
    //           value - where the number goes
    //           i - byte counter
    //           c - byte just read
    //return: 1 if read, 0 if the file ended

    *value = 0;
    for (int i = 0; i < 4; i++){
        int c = fgetc(in);
        if (c == EOF){
            return 0;
        }
        *value = (*value << 8) | (unsigned int)c;
    }
    return 1;
}

int readString(FILE *in, int len, char **text){
    //purpose: read len bytes into a new '\0' terminated string
    //variables: in - the file
    //           len - number of bytes to read
    //           text - where the new string goes (NULL if it fails)
    //return: 1 if read, 0 if the file ended, the bytes had a '\0' in them,
    //        or malloc failed

    *text = malloc(len + 1);
    if (*text == NULL){
        return 0;
    }
    if (fread(*text, 1, len, in) != (size_t)len || memchr(*text, '\0', len) != NULL){
        free(*text);
        *text = NULL;
        return 0;
    }
    (*text)[len] = '\0';
    return 1;
}

int readHeader(FILE *in, unsigned int *count){
    //purpose: read and check the 8 byte header
    //variables: in - the file
    //           count - where the record count goes
    //           magic - the first 4 bytes
    //           version, flag - version byte and version flag byte
    //return: 1 if the header is valid, 0 if not

    char magic[4];
    if (fread(magic, 1, 4, in) != 4 || memcmp(magic, INVP, 4) != 0){
        return 0;
    }
    int version = fgetc(in);
    if (version != VERSION){
        return 0;
    }
    if (!readU16(in, count)){
        return 0;
    }
    int flag = fgetc(in);
    if (flag != 0){
        return 0;
    }
    return 1;
}

int readRecord(FILE *in, Record *rec){
    //purpose: read one record and check it
    //variables: in - the file
    //           rec - record to fill in (sku and note are malloc'd)
    //           event, quantity, skuLen, noteLen - bytes read from the file
    //return: 1 if the record is valid, 0 if the file is corrupt

    (*rec).sku = NULL;
    (*rec).note = NULL;

    if (!readU32(in, &(*rec).timestamp)){
        return 0;
    }
    int event = fgetc(in);
    int quantity = fgetc(in);
    int skuLen = fgetc(in);
    if (event == EOF || quantity == EOF || skuLen == EOF){
        return 0;
    }
    //reserved bits must be zero
    if ((event & RESERVED_BITS) != 0){
        return 0;
    }
    if (skuLen < 1 || skuLen > MAX_SKU_LEN){
        return 0;
    }
    (*rec).even = (unsigned char)event;
    (*rec).quantity = (char)quantity;

    if (!readString(in, skuLen, &(*rec).sku)){
        return 0;
    }

    int noteLen = fgetc(in);
    if (noteLen == EOF){
        free((*rec).sku);
        (*rec).sku = NULL;
        return 0;
    }
    //a single event's note is at most 254, a run also needs its count byte
    if ((event & RUN_BIT) == 0 && noteLen > MAX_NOTE_LEN){
        free((*rec).sku);
        (*rec).sku = NULL;
        return 0;
    }
    if ((event & RUN_BIT) != 0 && noteLen < 1){
        free((*rec).sku);
        (*rec).sku = NULL;
        return 0;
    }
    //(readString also rejects a run count of 0, since that is a '\0' byte)
    if (!readString(in, noteLen, &(*rec).note)){
        free((*rec).sku);
        (*rec).sku = NULL;
        return 0;
    }
    return 1;
}

int loadRecords(FILE *in, RecordArray *arr){
    //purpose: read the whole .bin file into the array
    //variables: in - the open .bin file
    //           arr - array to fill
    //           count - record count from the header
    //           i - record number
    //           rec - record just read
    //return: 1 if the file was valid, 0 if not (an error is printed)

    unsigned int count;
    if (!readHeader(in, &count)){
        fprintf(stderr, "Error: binary file has a missing or bad header\n");
        return 0;
    }

    for (unsigned int i = 0; i < count; i++){
        Record rec;
        if (!readRecord(in, &rec)){
            fprintf(stderr, "Error: binary file is corrupt (record %u)\n", i + 1);
            return 0;
        }
        if (!addToArray(arr, rec)){
            free(rec.sku);
            free(rec.note);
            fprintf(stderr, "Error: out of memory\n");
            return 0;
        }
    }

    //the header count has to match what is in the file
    if (fgetc(in) != EOF){
        fprintf(stderr, "Error: binary file is corrupt (more data than the header says)\n");
        return 0;
    }
    return 1;
}

void initArray(RecordArray *arr){
    //purpose: start an empty array
    //variables: arr - the array
    //return: nothing

    (*arr).records = NULL;
    (*arr).count = 0;
    (*arr).capacity = 0;
}

int addToArray(RecordArray *arr, Record rec){
    //purpose: add a record, doubling the array with realloc when it is full
    //variables: arr - the array
    //           rec - record to add (the array takes over its sku and note)
    //           newCap - new capacity
    //           bigger - the realloc'd array
    //return: 1 if added, 0 if realloc failed (the old array is still valid)

    if ((*arr).count == (*arr).capacity){
        int newCap;
        if ((*arr).capacity == 0){
            newCap = INIT_SIZE;
        }
        else{
            newCap = (*arr).capacity * 2;
        }
        //use a temp so the old array isn't lost if realloc fails
        Record *bigger = realloc((*arr).records, newCap * sizeof(Record));
        if (bigger == NULL){
            return 0;
        }
        (*arr).records = bigger;
        (*arr).capacity = newCap;
    }
    (*arr).records[(*arr).count] = rec;
    (*arr).count++;
    return 1;
}

void freeArray(RecordArray *arr){
    //purpose: free every record's strings and the array
    //variables: arr - the array
    //           i - index of the record
    //return: nothing

    for (int i = 0; i < (*arr).count; i++){
        free((*arr).records[i].sku);
        free((*arr).records[i].note);
    }
    free((*arr).records);
    initArray(arr);
}

int eventType(Record *rec){
    //purpose: get IN, OUT, ADJ or ALERT out of the event byte
    //variables: rec - the record
    //return: the event type (0 to 3)

    return (*rec).even & TYPE_BITS;
}

int isFlagged(Record *rec){
    //purpose: check the flagged for review bit
    //variables: rec - the record
    //return: 1 if flagged, 0 if not

    return ((*rec).even & FLAG_BIT) != 0;
}

int runCount(Record *rec){
    //purpose: how many events this record stands for
    //variables: rec - the record
    //return: the count in the first note byte for a run, otherwise 1

    if (((*rec).even & RUN_BIT) != 0){
        return (unsigned char)(*rec).note[0];
    }
    return 1;
}

int parseType(char *text){
    //purpose: turn the -e argument into an event type
    //variables: text - the argument
    //return: IN, OUT, ADJ or ALERT, or -1 if it isn't one of them

    if (strcmp(text, "IN") == 0){
        return IN;
    }
    if (strcmp(text, "OUT") == 0){
        return OUT;
    }
    if (strcmp(text, "ADJ") == 0){
        return ADJ;
    }
    if (strcmp(text, "ALERT") == 0){
        return ALERT;
    }
    return -1;
}

int parseTop(char *text){
    //purpose: turn the -t argument into a number
    //variables: text - the argument
    //           value - the number so far
    //           i - index into the text
    //return: the number (1 or more), or -1 if it isn't a positive whole number

    long value = 0;
    if (text[0] == '\0'){
        return -1;
    }
    for (int i = 0; text[i] != '\0'; i++){
        if (text[i] < '0' || text[i] > '9'){
            return -1;
        }
        value = value * 10 + (text[i] - '0');
        if (value > 1000000){
            value = 1000000;    //more than there could ever be, stop growing
        }
    }
    if (value < 1){
        return -1;
    }
    return (int)value;
}

int compareSku(const void *a, const void *b){
    //purpose: qsort compare for records, alphabetical by sku
    //variables: a, b - the records
    //return: <0, 0 or >0 like strcmp

    const Record *ra = a;
    const Record *rb = b;
    return strcmp((*ra).sku, (*rb).sku);
}

int compareTotal(const void *a, const void *b){
    //purpose: qsort compare for items, biggest total first, ties alphabetical
    //variables: a, b - the items
    //return: <0 if a goes first, >0 if b goes first

    const Item *ia = a;
    const Item *ib = b;
    if ((*ia).total > (*ib).total){
        return -1;
    }
    if ((*ia).total < (*ib).total){
        return 1;
    }
    return strcmp((*ia).sku, (*ib).sku);
}

int buildItems(RecordArray *arr, int type, Item **items, int *count){
    //purpose: add up net stock and total moved for each sku in one pass
    //         (records are sorted by sku first, so each sku is one block)
    //variables: arr - the records (gets sorted)
    //           type - only count this event type, or ALL_TYPES
    //           items - new array of items, alphabetical by sku
    //           count - number of items
    //           capacity - size of the items array
    //           i - index of the record
    //           rec - the record
    //           amount - quantity times run count
    //           cur - the item for this record's sku
    //return: 1 if done, 0 if malloc failed

    *items = NULL;
    *count = 0;
    int capacity = 0;

    qsort((*arr).records, (*arr).count, sizeof(Record), compareSku);

    for (int i = 0; i < (*arr).count; i++){
        Record *rec = &(*arr).records[i];
        if (type != ALL_TYPES && eventType(rec) != type){
            continue;
        }

        //new sku: start a new item
        if (*count == 0 || strcmp((*items)[*count - 1].sku, (*rec).sku) != 0){
            if (*count == capacity){
                int newCap;
                if (capacity == 0){
                    newCap = INIT_SIZE;
                }
                else{
                    newCap = capacity * 2;
                }
                Item *bigger = realloc(*items, newCap * sizeof(Item));
                if (bigger == NULL){
                    free(*items);
                    *items = NULL;
                    *count = 0;
                    return 0;
                }
                *items = bigger;
                capacity = newCap;
            }
            (*items)[*count].sku = (*rec).sku;
            (*items)[*count].net = 0;
            (*items)[*count].total = 0;
            (*count)++;
        }

        Item *cur = &(*items)[*count - 1];
        long long amount = (long long)(signed char)(*rec).quantity * runCount(rec);
        if (eventType(rec) == IN){
            (*cur).net = (*cur).net + amount;
            (*cur).total = (*cur).total + amount;
        }
        else if (eventType(rec) == OUT){
            (*cur).net = (*cur).net - amount;
            (*cur).total = (*cur).total + amount;
        }
        else if (eventType(rec) == ADJ){
            (*cur).net = (*cur).net + amount;
            (*cur).total = (*cur).total + amount;
        }
        //ALERT always has quantity 0, so it changes nothing
    }
    return 1;
}

int writeReport(FILE *out, RecordArray *arr, int type, int top){
    //purpose: write the summary report
    //variables: out - the report file
    //           arr - the records
    //           type - only report this event type, or ALL_TYPES
    //           top - how many top items to print, or -1 for all
    //           total, alerts, flagged - event counts (runs count as their size)
    //           i - index of the record or item
    //           items, itemCount - totals per sku
    //return: 1 if written, 0 if malloc failed or there was a write error

    long total = 0;
    long alerts = 0;
    long flagged = 0;

    for (int i = 0; i < (*arr).count; i++){
        Record *rec = &(*arr).records[i];
        if (type != ALL_TYPES && eventType(rec) != type){
            continue;
        }
        total = total + runCount(rec);
        if (eventType(rec) == ALERT){
            alerts = alerts + runCount(rec);
        }
        if (isFlagged(rec)){
            flagged = flagged + runCount(rec);
        }
    }

    Item *items;
    int itemCount;
    if (!buildItems(arr, type, &items, &itemCount)){
        fprintf(stderr, "Error: out of memory\n");
        return 0;
    }

    fprintf(out, "Total events: %ld\n", total);
    fprintf(out, "Alerts: %ld\n", alerts);
    fprintf(out, "Flagged: %ld\n", flagged);

    //items are already alphabetical
    fprintf(out, "\nNet stock:\n");
    for (int i = 0; i < itemCount; i++){
        fprintf(out, "%s %lld\n", items[i].sku, items[i].net);
    }

    qsort(items, itemCount, sizeof(Item), compareTotal);
    fprintf(out, "\nTop items:\n");
    for (int i = 0; i < itemCount && (top == -1 || i < top); i++){
        fprintf(out, "%s %lld\n", items[i].sku, items[i].total);
    }

    free(items);
    return !ferror(out);
}
