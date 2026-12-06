/* testInv.c
 *
 * Tests for packInv and readInv. Run with "make test" from the main folder
 * (all paths are relative to it). Temporary files go in testing/out/.
 *
 * Author: Nihal Grewal and Paolo Brillante
 * Lab instructor: Sajid Khan 
 * Lecture instructor: Ardy RD
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../sharedInv.h"
#include "../packInv.h"
#include "../readInv.h"

#define LOG_FILE "testing/out/test.log"
#define BIN_FILE "testing/out/test.bin"
#define REPORT_FILE "testing/out/report.log"
#define HEADER HEADER_LINE "\n"

int checks = 0;
int failures = 0;

void check(int ok, char *what){
    //purpose: record one check and print it if it failed
    //variables: ok - 1 if the check passed, 0 if it failed
    //           what - description of the check
    //return: nothing

    checks++;
    if (!ok){
        failures++;
        printf("  FAIL: %s\n", what);
    }
}

void result(char *name, int failuresBefore){
    //purpose: print PASS or FAIL for a test
    //variables: name - name of the test
    //           failuresBefore - failure count before the test ran
    //return: nothing

    if (failures == failuresBefore){
        printf("[PASS] %s\n", name);
    }
    else{
        printf("[FAIL] %s\n", name);
    }
}

void writeText(char *path, char *text){
    //purpose: write a string to a file (used to make test logs)
    //variables: path - file to write
    //           text - what to put in it
    //           f - the file
    //return: nothing

    FILE *f = fopen(path, "wb");
    if (f == NULL){
        printf("  could not create %s (run from the main folder)\n", path);
        return;
    }
    fputs(text, f);
    fclose(f);
}

void writeBytes(char *path, unsigned char *bytes, int len){
    //purpose: write raw bytes to a file (used to make test .bin files)
    //variables: path - file to write
    //           bytes, len - the bytes
    //           f - the file
    //return: nothing

    FILE *f = fopen(path, "wb");
    if (f == NULL){
        return;
    }
    fwrite(bytes, 1, len, f);
    fclose(f);
}

int readBytes(char *path, unsigned char *buf, int max){
    //purpose: read a whole file into buf
    //variables: path - file to read
    //           buf, max - where the bytes go and how many fit
    //           f - the file
    //           n - bytes read
    //return: number of bytes read, or -1 if the file doesn't exist

    FILE *f = fopen(path, "rb");
    if (f == NULL){
        return -1;
    }
    int n = (int)fread(buf, 1, max, f);
    fclose(f);
    return n;
}

int fileExists(char *path){
    //purpose: check if a file exists
    //variables: path - the file
    //           f - the file
    //return: 1 if it does, 0 if not

    FILE *f = fopen(path, "rb");
    if (f == NULL){
        return 0;
    }
    fclose(f);
    return 1;
}

void pack(char *flags){
    //purpose: run packInventory on LOG_FILE -> BIN_FILE (old output removed first)
    //variables: flags - "-s", "-c", "-sc" or "" for none
    //           withFlags, without - argv to pass
    //return: nothing

    remove(BIN_FILE);
    char *withFlags[] = {"main", "-i", LOG_FILE, "-o", BIN_FILE, flags, NULL};
    char *without[] = {"main", "-i", LOG_FILE, "-o", BIN_FILE, NULL};
    if (flags[0] == '\0'){
        packInventory(5, without);
    }
    else{
        packInventory(6, withFlags);
    }
}

void report(char *flag, char *value){
    //purpose: run readInventory on BIN_FILE -> REPORT_FILE (old output removed first)
    //variables: flag, value - one option like "-e" "OUT", or NULL for none
    //           withFlag, without - argv to pass
    //return: nothing

    remove(REPORT_FILE);
    char *withFlag[] = {"main", "-i", BIN_FILE, "-o", REPORT_FILE, flag, value, NULL};
    char *without[] = {"main", "-i", BIN_FILE, "-o", REPORT_FILE, NULL};
    if (flag == NULL){
        readInventory(5, without);
    }
    else{
        readInventory(7, withFlag);
    }
}

int recordCount(){
    //purpose: read the record count from BIN_FILE's header
    //variables: buf - first bytes of the file
    //return: the count, or -1 if there is no file
    unsigned char buf[8];
    if (readBytes(BIN_FILE, buf, 8) != 8){
        return -1;
    }
    return buf[5] * 256 + buf[6];
}

int lineOk(char *text){
    //purpose: run parseLine on a copy of a line
    //variables: text - the line
    //           line - copy that parseLine can cut up
    //           rec - parsed record
    //return: what parseLine returned

    char line[LINE_SIZE];
    Record rec;
    strcpy(line, text);
    return parseLine(line, &rec);
}

void testHeader(){
    //purpose: header line must match exactly
    //variables: before - failure count before this test
    //return: nothing

    int before = failures;
    check(checkHeader("<datetime>|<event>|<item>|<quantity>|<note>"), "exact header ok");
    check(!checkHeader("<datetime>|<event>|<item>|<quantity>"), "short header rejected");
    check(!checkHeader("datetime|event|item|quantity|note"), "header without <> rejected");
    check(!checkHeader("11/11/26 22:14:07|OUT|SKU2003|5|sale"), "data line rejected as header");

    //whole file: missing header means no output
    writeText(LOG_FILE, "11/11/26 22:14:07|OUT|SKU2003|5|sale\n");
    pack("");
    check(!fileExists(BIN_FILE), "no .bin made without a header");

    writeText(LOG_FILE, "");
    pack("");
    check(!fileExists(BIN_FILE), "no .bin made for an empty file");

    //header only: valid file with 0 records
    writeText(LOG_FILE, HEADER);
    pack("");
    check(recordCount() == 0, "header only gives 0 records");

    //Windows line endings
    writeText(LOG_FILE, HEADER_LINE "\r\n11/11/26 22:14:07|OUT|SKU2003|5|sale\r\n");
    pack("");
    check(recordCount() == 1, "\\r\\n line endings accepted");
    result("header", before);
}

void testDates(){
    //purpose: date/time parsing and the unix time conversion
    //variables: before - failure count before this test
    //           ts - timestamp returned
    //return: nothing

    int before = failures;
    unsigned int ts = 0;
    check(parseDateTime("11/11/26 22:14:07", &ts) && ts == 1794435247, "spec example is 1794435247");
    check(parseDateTime("01/01/00 00:00:00", &ts) && ts == 946684800, "01/01/2000 is 946684800");
    check(parseDateTime("29/02/28 12:00:00", &ts), "29 Feb on a leap year ok");
    check(!parseDateTime("29/02/26 12:00:00", &ts), "29 Feb on a normal year rejected");
    check(!parseDateTime("31/04/26 12:00:00", &ts), "31 April rejected");
    check(!parseDateTime("00/04/26 12:00:00", &ts), "day 0 rejected");
    check(!parseDateTime("10/13/26 12:00:00", &ts), "month 13 rejected");
    check(!parseDateTime("10/10/26 24:00:00", &ts), "hour 24 rejected");
    check(!parseDateTime("10/10/26 23:60:00", &ts), "minute 60 rejected");
    check(!parseDateTime("10/10/26 23:59:60", &ts), "second 60 rejected");
    check(!parseDateTime("1/10/26 23:59:59", &ts), "one digit day rejected");
    check(!parseDateTime("10-10-26 23:59:59", &ts), "wrong separators rejected");
    check(!parseDateTime("10/10/2026 23:59:59", &ts), "4 digit year rejected");
    check(!parseDateTime("10/10/26", &ts), "missing time rejected");
    check(!parseDateTime("", &ts), "empty rejected");
    result("dates", before);
}

void testEvents(){
    //purpose: event names, the * flag and the event byte
    //variables: before - failure count before this test
    //           ev - event byte returned
    //           text - copy of the event (parseEvent removes the *)
    //return: nothing

    int before = failures;
    unsigned char ev = 0xFF;
    char text[16];

    strcpy(text, "IN");
    check(parseEvent(text, &ev) && ev == 0x00, "IN is 0x00");
    strcpy(text, "OUT");
    check(parseEvent(text, &ev) && ev == 0x01, "OUT is 0x01");
    strcpy(text, "ADJ");
    check(parseEvent(text, &ev) && ev == 0x02, "ADJ is 0x02");
    strcpy(text, "ALERT");
    check(parseEvent(text, &ev) && ev == 0x03, "ALERT is 0x03");
    strcpy(text, "OUT*");
    check(parseEvent(text, &ev) && ev == 0x05, "OUT* is 0x05 (flag bit)");
    strcpy(text, "ADJ*");
    check(parseEvent(text, &ev) && ev == 0x06, "ADJ* is 0x06");

    strcpy(text, "IN**");
    check(!parseEvent(text, &ev), "two stars rejected");
    strcpy(text, "*");
    check(!parseEvent(text, &ev), "star alone rejected");
    strcpy(text, "out");
    check(!parseEvent(text, &ev), "lower case rejected");
    strcpy(text, "SALE");
    check(!parseEvent(text, &ev), "unknown event rejected");
    strcpy(text, "*IN");
    check(!parseEvent(text, &ev), "star in front rejected");
    result("events", before);
}

void testQuantities(){
    //purpose: quantity must be a whole number from -128 to 127
    //variables: before - failure count before this test
    //           q - quantity returned
    //return: nothing

    int before = failures;
    char q = 0;
    check(parseQuantity("127", &q) && q == 127, "127 ok");
    check(parseQuantity("-128", &q) && (signed char)q == -128, "-128 ok");
    check(parseQuantity("0", &q) && q == 0, "0 ok");
    check(parseQuantity("-2", &q) && (signed char)q == -2, "-2 ok");
    check(!parseQuantity("128", &q), "128 rejected");
    check(!parseQuantity("-129", &q), "-129 rejected");
    check(!parseQuantity("99999999999999999999", &q), "huge number rejected");
    check(!parseQuantity("", &q), "empty rejected");
    check(!parseQuantity("-", &q), "minus alone rejected");
    check(!parseQuantity("5a", &q), "5a rejected");
    check(!parseQuantity(" 5", &q), "space rejected");
    check(!parseQuantity("+5", &q), "plus sign rejected");
    check(!parseQuantity("2.5", &q), "decimal rejected");
    result("quantities", before);
}

void testLines(){
    //purpose: whole line checks (fields, sku and note limits, ALERT rule)
    //variables: before - failure count before this test
    //           sku, note - long strings for the length limits
    //           line - line built from them
    //return: nothing

    int before = failures;
    char sku[100];
    char note[300];
    char line[LINE_SIZE];

    check(lineOk("11/11/26 22:14:07|OUT|SKU2003|5|sale"), "spec line ok");
    check(lineOk("07/11/26 21:32:44|ADJ*|SKU2018|-3|damaged in transit"), "note with spaces ok");
    check(lineOk("07/11/26 17:32:47|ALERT|SKU1013|0|restock needed"), "ALERT with 0 ok");
    check(lineOk("07/11/26 17:32:47|IN|SKU1013|1|-"), "- note ok");
    check(!lineOk("07/11/26 17:32:47|ALERT|SKU1013|3|restock"), "ALERT with 3 rejected");
    check(!lineOk("11/11/26 22:14:07|OUT|SKU2003|5|"), "empty note rejected");
    check(!lineOk("11/11/26 22:14:07|OUT|SKU2003|5"), "4 fields rejected");
    check(!lineOk("11/11/26 22:14:07|OUT|SKU2003|5|sale|extra"), "6 fields rejected");
    check(!lineOk("11/11/26 22:14:07|OUT||5|sale"), "empty sku rejected");
    check(!lineOk("11/11/26 22:14:07|BUY|SKU2003|5|sale"), "bad event rejected");
    check(!lineOk("32/11/26 22:14:07|OUT|SKU2003|5|sale"), "bad date rejected");
    check(!lineOk("11/11/26 22:14:07|OUT|SKU2003|500|sale"), "bad quantity rejected");

    memset(sku, 'A', 64);
    sku[64] = '\0';
    sprintf(line, "11/11/26 22:14:07|OUT|%s|5|sale", sku);
    check(lineOk(line), "64 char sku ok");
    sku[64] = 'A';
    sku[65] = '\0';
    sprintf(line, "11/11/26 22:14:07|OUT|%s|5|sale", sku);
    check(!lineOk(line), "65 char sku rejected");

    memset(note, 'n', 254);
    note[254] = '\0';
    sprintf(line, "11/11/26 22:14:07|OUT|SKU1|5|%s", note);
    check(lineOk(line), "254 byte note ok");
    note[254] = 'n';
    note[255] = '\0';
    sprintf(line, "11/11/26 22:14:07|OUT|SKU1|5|%s", note);
    check(!lineOk(line), "255 byte note rejected");
    result("line parsing", before);
}

void testSkipLines(){
    //purpose: blank and malformed lines in a file are skipped, the rest are kept
    //variables: before - failure count before this test
    //           big - a line longer than the read buffer
    //           text - the log
    //return: nothing

    int before = failures;
    char big[3000];
    char text[4000];
    memset(big, 'x', 2000);
    big[2000] = '\0';

    sprintf(text, HEADER
        "\n"
        "11/11/26 22:14:07|OUT|SKU2003|5|sale\n"
        "   \n"
        "garbage\n"
        "11/11/26 22:14:07|OUT|SKU2003|5\n"
        "%s\n"
        "11/11/26 25:14:07|OUT|SKU2003|5|sale\n"
        "11/11/26 22:14:08|IN|SKU2003|5|after the long line\n", big);
    writeText(LOG_FILE, text);
    pack("");
    check(recordCount() == 2, "2 good lines kept, the rest skipped");
    result("blank and malformed lines", before);
}

void testEncoding(){
    //purpose: the first example in the spec, byte for byte
    //variables: before - failure count before this test
    //           expect - bytes from the spec (header + record)
    //           buf, n - bytes in the file
    //return: nothing

    int before = failures;
    unsigned char expect[] = {'I', 'N', 'V', 'P', 1, 0, 1, 0,
        0x6A, 0xF4, 0xE8, 0xAF, 0x01, 0x05, 0x07,
        'S', 'K', 'U', '2', '0', '0', '3', 0x04, 's', 'a', 'l', 'e'};
    unsigned char buf[100];

    writeText(LOG_FILE, HEADER "11/11/26 22:14:07|OUT|SKU2003|5|sale\n");
    pack("");
    int n = readBytes(BIN_FILE, buf, 100);
    check(n == sizeof(expect), "file is 27 bytes");
    check(n == sizeof(expect) && memcmp(buf, expect, n) == 0, "bytes match the spec");

    //no note and a negative quantity
    writeText(LOG_FILE, HEADER "11/11/26 22:14:07|ADJ*|A|-2|-\n");
    pack("");
    n = readBytes(BIN_FILE, buf, 100);
    check(n == 8 + 4 + 1 + 1 + 1 + 1 + 1, "- note is stored with length 0");
    check(n > 15 && buf[12] == 0x06 && buf[13] == 0xFE && buf[15] == 'A' && buf[16] == 0, "event 0x06, quantity 0xFE, note length 0");
    result("encoding (spec example)", before);
}

void testCollapse(){
    //purpose: the -c example in the spec, byte for byte
    //variables: before - failure count before this test
    //           expect - bytes from the spec
    //           buf, n - bytes in the file
    //return: nothing

    int before = failures;
    unsigned char expect[] = {'I', 'N', 'V', 'P', 1, 0, 1, 0,
        0x6A, 0xF4, 0xE8, 0xAF, 0x09, 0x05, 0x07,
        'S', 'K', 'U', '2', '0', '0', '3', 0x05, 0x03, 's', 'a', 'l', 'e'};
    unsigned char buf[100];

    writeText(LOG_FILE, HEADER
        "11/11/26 22:14:07|OUT|SKU2003|5|sale\n"
        "11/11/26 22:14:15|OUT|SKU2003|5|sale\n"
        "11/11/26 22:14:22|OUT|SKU2003|5|sale\n");
    pack("-c");
    int n = readBytes(BIN_FILE, buf, 100);
    check(n == sizeof(expect) && memcmp(buf, expect, n) == 0, "bytes match the spec");

    //without -c nothing is collapsed
    pack("");
    check(recordCount() == 3, "no -c keeps 3 records");

    //anything different breaks the run
    writeText(LOG_FILE, HEADER
        "11/11/26 22:14:07|OUT|SKU2003|5|sale\n"
        "11/11/26 22:14:08|OUT*|SKU2003|5|sale\n"
        "11/11/26 22:14:09|OUT|SKU2003|4|sale\n"
        "11/11/26 22:14:10|OUT|SKU2004|4|sale\n"
        "11/11/26 22:14:11|OUT|SKU2004|4|sold\n"
        "12/11/26 22:14:11|OUT|SKU2004|4|sold\n"
        "12/11/26 22:14:12|IN|SKU2004|4|sold\n");
    pack("-c");
    check(recordCount() == 7, "flag, quantity, sku, note, date and event all break a run");

    //runs only join records next to each other
    writeText(LOG_FILE, HEADER
        "11/11/26 22:14:07|OUT|A|5|sale\n"
        "11/11/26 22:14:08|OUT|B|5|sale\n"
        "11/11/26 22:14:09|OUT|A|5|sale\n");
    pack("-c");
    check(recordCount() == 3, "matching records that aren't next to each other stay apart");

    //- notes can be collapsed too: note is just the count byte
    writeText(LOG_FILE, HEADER
        "11/11/26 22:14:07|IN|A|1|-\n"
        "11/11/26 22:14:08|IN|A|1|-\n");
    pack("-c");
    n = readBytes(BIN_FILE, buf, 100);
    check(n == 8 + 7 + 1 + 1 + 1 && buf[12] == 0x08 && buf[16] == 1 && buf[17] == 2, "collapsed - note is length 1 holding the count");
    result("collapse (spec example)", before);
}

void testLongRun(){
    //purpose: 300 matching events become a 255 run and a 45 run,
    //         each with the earliest timestamp of its run
    //variables: before - failure count before this test
    //           f - the log file
    //           i - event number
    //           buf, n - bytes in the file
    //           ts1, ts2 - timestamps of the two records
    //           second - where the second record starts
    //return: nothing

    int before = failures;
    unsigned char buf[100];

    FILE *f = fopen(LOG_FILE, "w");
    if (f == NULL){
        check(0, "could not make log");
        return;
    }
    fprintf(f, HEADER);
    for (int i = 0; i < 300; i++){
        //count down so the earliest time of each run is its last event
        fprintf(f, "11/11/26 22:%02d:%02d|OUT|X|1|s\n", (299 - i) / 60, (299 - i) % 60);
    }
    fclose(f);

    pack("-c");
    int n = readBytes(BIN_FILE, buf, 100);
    check(recordCount() == 2, "300 events -> 2 records");
    //each record: 4 + 1 + 1 + 1 + 1 + 1 + 2 = 11 bytes
    check(n == 8 + 11 + 11, "file size is right");
    check(buf[12] == 0x09 && buf[17] == 255, "first record holds 255");
    int second = 8 + 11;
    check(buf[second + 4] == 0x09 && buf[second + 9] == 45, "second record holds 45");

    unsigned int ts1 = (buf[8] << 24) | (buf[9] << 16) | (buf[10] << 8) | buf[11];
    unsigned int ts2 = (buf[second] << 24) | (buf[second + 1] << 16) | (buf[second + 2] << 8) | buf[second + 3];
    unsigned int base;
    parseDateTime("11/11/26 22:00:00", &base);
    check(ts1 == base + 45, "first run has its earliest time (22:00:45)");
    check(ts2 == base, "second run has its earliest time (22:00:00)");

    //exactly 256: second record is a single event, not a run of 1
    f = fopen(LOG_FILE, "w");
    fprintf(f, HEADER);
    for (int i = 0; i < 256; i++){
        fprintf(f, "11/11/26 22:00:00|OUT|X|1|s\n");
    }
    fclose(f);
    pack("-c");
    n = readBytes(BIN_FILE, buf, 100);
    check(n == 8 + 11 + 10 && buf[8 + 11 + 4] == 0x01, "256 events -> run of 255 + single event");
    result("runs longer than 255", before);
}

void testSort(){
    //purpose: -s sorts by time and keeps equal times in input order;
    //         -s -c sorts first then collapses
    //variables: before - failure count before this test
    //           list - list built by hand
    //           rec - record added to it
    //           cur - node being checked
    //           ok - 1 while the order is right
    //           last - timestamp of the previous node
    //           times, ids - test data
    //           i - index
    //           idText - sku for each record
    //return: nothing

    int before = failures;
    List list;
    initList(&list);
    unsigned int times[6] = {50, 10, 30, 10, 0, 30};
    char idText[6][2] = {"a", "b", "c", "d", "e", "f"};
    for (int i = 0; i < 6; i++){
        Record rec;
        rec.timestamp = times[i];
        rec.even = OUT;
        rec.quantity = 1;
        rec.sku = idText[i];
        rec.note = "";
        addRecord(&list, rec);
    }
    sortList(&list);

    char order[7];
    int i = 0;
    Node *cur = list.head;
    while (cur != NULL && i < 6){
        order[i] = (*cur).rec.sku[0];
        i++;
        cur = (*cur).next;
    }
    order[i] = '\0';
    check(strcmp(order, "ebdcfa") == 0, "sorted by time, ties keep input order");
    check(list.tail != NULL && (*list.tail).rec.sku[0] == 'a' && (*list.tail).next == NULL, "tail is the last node");
    check(list.count == 6, "count unchanged");
    freeList(&list);
    check(list.head == NULL && list.count == 0, "list empty after free");

    //A,B,A: -c alone can't join the As, -s -c can
    writeText(LOG_FILE, HEADER
        "11/11/26 22:14:09|OUT|A|5|sale\n"
        "11/11/26 22:14:08|OUT|B|5|sale\n"
        "11/11/26 22:14:07|OUT|A|5|sale\n");
    pack("-c");
    check(recordCount() == 3, "-c alone collapses in input order");
    pack("-sc");
    check(recordCount() == 3, "-sc: sorted is A(07) B(08) A(09), still 3");

    writeText(LOG_FILE, HEADER
        "11/11/26 22:14:09|OUT|A|5|sale\n"
        "11/11/26 22:14:07|OUT|B|5|sale\n"
        "11/11/26 22:14:08|OUT|A|5|sale\n");
    pack("-c");
    check(recordCount() == 3, "-c alone: A B A stays 3");
    pack("-sc");
    check(recordCount() == 2, "-sc: sorted B A A collapses to 2");

    //sorted file has ascending timestamps
    pack("-s");
    unsigned char buf[100];
    int n = readBytes(BIN_FILE, buf, 100);
    check(n > 30 && buf[11] == 0xAF && buf[8 + 13 + 3] == 0xB0, "-s writes the oldest record first");
    result("sorting", before);
}

void testArray(){
    //purpose: the record array starts at INIT_SIZE and doubles with realloc
    //variables: before - failure count before this test
    //           arr - the array
    //           i - record number
    //           rec - record added
    //           ok - 1 while every record is still correct
    //return: nothing

    int before = failures;
    RecordArray arr;
    initArray(&arr);
    check(arr.capacity == 0 && arr.records == NULL, "starts empty");

    for (int i = 0; i < 100; i++){
        Record rec;
        rec.timestamp = i;
        rec.even = IN;
        rec.quantity = 1;
        rec.sku = malloc(8);
        rec.note = malloc(1);
        sprintf(rec.sku, "S%d", i);
        rec.note[0] = '\0';
        addToArray(&arr, rec);
        if (i == 0){
            check(arr.capacity == INIT_SIZE, "first add gives INIT_SIZE");
        }
        if (i == INIT_SIZE){
            check(arr.capacity == INIT_SIZE * 2, "doubles when full");
        }
    }
    check(arr.count == 100, "100 records");
    int ok = 1;
    for (int i = 0; i < 100; i++){
        if (arr.records[i].timestamp != (unsigned int)i){
            ok = 0;
        }
    }
    check(ok, "records kept in order after every realloc");
    freeArray(&arr);
    check(arr.count == 0 && arr.records == NULL, "empty after free");
    result("dynamic array", before);
}

int sameFile(char *a, char *b){
    //purpose: check two text files are the same
    //variables: a, b - file names
    //           bufA, bufB, na, nb - their contents
    //return: 1 if the same, 0 if not

    unsigned char bufA[4096];
    unsigned char bufB[4096];
    int na = readBytes(a, bufA, 4096);
    int nb = readBytes(b, bufB, 4096);
    return na >= 0 && na == nb && memcmp(bufA, bufB, na) == 0;
}

void testReport(){
    //purpose: the report for the sample log matches the hand-worked answer,
    //         with and without -c (collapsed runs count as their size)
    //variables: before - failure count before this test
    //           args - argv for packing the sample
    //return: nothing

    int before = failures;
    remove(BIN_FILE);
    char *args[] = {"main", "-i", "testing/logSample.log", "-o", BIN_FILE, NULL};
    packInventory(5, args);
    check(recordCount() == 15, "sample has 15 records");
    report(NULL, NULL);
    check(sameFile(REPORT_FILE, "testing/expectedSample.txt"), "report matches testing/expectedSample.txt");

    remove(BIN_FILE);
    char *argsC[] = {"main", "-sc", "-i", "testing/logSample.log", "-o", BIN_FILE, NULL};
    packInventory(6, argsC);
    check(recordCount() == 13, "sample with -sc has 13 records");
    report(NULL, NULL);
    check(sameFile(REPORT_FILE, "testing/expectedSample.txt"), "collapsed file gives the same report");

    //the spec's top items example: 45 + 10 - 2 = 53
    writeText(LOG_FILE, HEADER
        "11/11/26 22:14:07|IN|SKU2003|45|sale\n"
        "11/11/26 22:14:15|OUT|SKU2003|10|sale\n"
        "11/11/26 22:14:22|ADJ|SKU2003|-2|sale\n");
    pack("");
    report(NULL, NULL);
    writeText("testing/out/expect.log", "Total events: 3\nAlerts: 0\nFlagged: 0\n\nNet stock:\nSKU2003 33\n\nTop items:\nSKU2003 53\n");
    check(sameFile(REPORT_FILE, "testing/out/expect.log"), "net 45-10-2 = 33, total 45+10-2 = 53");
    result("report", before);
}

void testFilters(){
    //purpose: -e only reports one event type, -t cuts the top list
    //variables: before - failure count before this test
    //return: nothing

    int before = failures;
    writeText(LOG_FILE, HEADER
        "11/11/26 10:00:00|IN|B|10|x\n"
        "11/11/26 10:00:01|OUT*|B|3|x\n"
        "11/11/26 10:00:02|OUT*|B|3|x\n"
        "11/11/26 10:00:03|IN|A|20|x\n"
        "11/11/26 10:00:04|ALERT|C|0|low\n"
        "11/11/26 10:00:05|ALERT|C|0|low\n"
        "11/11/26 10:00:06|ADJ|A|-1|x\n");
    pack("-c");
    check(recordCount() == 5, "packed 5 records (two runs of 2)");

    report("-e", "OUT");
    writeText("testing/out/expect.log", "Total events: 2\nAlerts: 0\nFlagged: 2\n\nNet stock:\nB -6\n\nTop items:\nB 6\n");
    check(sameFile(REPORT_FILE, "testing/out/expect.log"), "-e OUT");

    report("-e", "ALERT");
    writeText("testing/out/expect.log", "Total events: 2\nAlerts: 2\nFlagged: 0\n\nNet stock:\nC 0\n\nTop items:\nC 0\n");
    check(sameFile(REPORT_FILE, "testing/out/expect.log"), "-e ALERT");

    report("-t", "2");
    writeText("testing/out/expect.log", "Total events: 7\nAlerts: 2\nFlagged: 2\n\nNet stock:\nA 19\nB 4\nC 0\n\nTop items:\nA 19\nB 16\n");
    check(sameFile(REPORT_FILE, "testing/out/expect.log"), "-t 2");

    report("-t", "50");
    writeText("testing/out/expect.log", "Total events: 7\nAlerts: 2\nFlagged: 2\n\nNet stock:\nA 19\nB 4\nC 0\n\nTop items:\nA 19\nB 16\nC 0\n");
    check(sameFile(REPORT_FILE, "testing/out/expect.log"), "-t bigger than the list");

    //empty file still gives a report
    writeText(LOG_FILE, HEADER);
    pack("");
    report(NULL, NULL);
    writeText("testing/out/expect.log", "Total events: 0\nAlerts: 0\nFlagged: 0\n\nNet stock:\n\nTop items:\n");
    check(sameFile(REPORT_FILE, "testing/out/expect.log"), "0 records");
    result("-e and -t", before);
}

void corrupt(unsigned char *bytes, int len, char *what){
    //purpose: write a bad .bin file and check no report is made
    //variables: bytes, len - the file
    //           what - description of the check
    //return: nothing

    writeBytes(BIN_FILE, bytes, len);
    report(NULL, NULL);
    check(!fileExists(REPORT_FILE), what);
}

void testCorrupt(){
    //purpose: readInv rejects bad .bin files
    //variables: before - failure count before this test
    //           good - a valid file with one record
    //           bad - a changed copy
    //return: nothing

    int before = failures;
    unsigned char good[] = {'I', 'N', 'V', 'P', 1, 0, 1, 0,
        0x6A, 0xF4, 0xE8, 0xAF, 0x01, 0x05, 0x07,
        'S', 'K', 'U', '2', '0', '0', '3', 0x04, 's', 'a', 'l', 'e'};
    unsigned char bad[64];
    int len = sizeof(good);

    writeBytes(BIN_FILE, good, len);
    report(NULL, NULL);
    check(fileExists(REPORT_FILE), "valid file gives a report");

    for (int bit = 4; bit < 8; bit++){
        memcpy(bad, good, len);
        bad[12] = bad[12] | (1 << bit);
        corrupt(bad, len, "reserved bit set rejected");
    }

    memcpy(bad, good, len);
    bad[0] = 'X';
    corrupt(bad, len, "bad INVP rejected");

    memcpy(bad, good, len);
    bad[4] = 2;
    corrupt(bad, len, "version 2 rejected");

    memcpy(bad, good, len);
    bad[7] = 1;
    corrupt(bad, len, "version flag 1 rejected");

    memcpy(bad, good, len);
    bad[6] = 0;
    corrupt(bad, len, "count 0 but data follows rejected");

    memcpy(bad, good, len);
    bad[6] = 2;
    corrupt(bad, len, "count 2 but only 1 record rejected");

    corrupt(good, len - 1, "truncated note rejected");
    corrupt(good, 10, "truncated timestamp rejected");
    corrupt(good, 5, "truncated header rejected");
    corrupt(good, 0, "empty file rejected");

    memcpy(bad, good, len);
    bad[len] = 0;
    corrupt(bad, len + 1, "extra byte at the end rejected");

    memcpy(bad, good, len);
    bad[14] = 0;
    corrupt(bad, len, "sku length 0 rejected");

    memcpy(bad, good, len);
    bad[14] = 65;
    corrupt(bad, len, "sku length 65 rejected");

    //run bit set: note must have a count byte that isn't 0
    memcpy(bad, good, len);
    bad[12] = 0x09;
    bad[22] = 0;
    corrupt(bad, 23, "run with no count byte rejected");

    memcpy(bad, good, len);
    bad[12] = 0x09;
    bad[23] = 0;
    corrupt(bad, len, "run count 0 rejected");

    remove(BIN_FILE);
    report(NULL, NULL);
    check(!fileExists(REPORT_FILE), "missing input file gives no report");
    result("corrupt .bin files", before);
}

void testTooMany(){
    //purpose: more than 65535 records can't fit the 2 byte count
    //variables: before - failure count before this test
    //           f - the log file
    //           i - line number
    //return: nothing

    int before = failures;
    FILE *f = fopen(LOG_FILE, "w");
    if (f == NULL){
        check(0, "could not make log");
        return;
    }
    fprintf(f, HEADER);
    for (int i = 0; i < 65536; i++){
        fprintf(f, "11/11/26 10:00:00|IN|S%d|1|x\n", i % 2);
    }
    fclose(f);

    pack("");
    check(!fileExists(BIN_FILE), "65536 records: no .bin made");

    //with -c the S0/S1 lines don't match each other, so still too many
    pack("-sc");
    check(!fileExists(BIN_FILE), "65536 records that can't collapse: no .bin made");

    f = fopen(LOG_FILE, "w");
    fprintf(f, HEADER);
    for (int i = 0; i < 65535; i++){
        fprintf(f, "11/11/26 10:00:00|IN|S%d|1|x\n", i % 2);
    }
    fclose(f);
    pack("");
    check(recordCount() == 65535, "65535 records fit exactly");
    report(NULL, NULL);
    check(fileExists(REPORT_FILE), "65535 records can be read back");

    f = fopen(LOG_FILE, "w");
    fprintf(f, HEADER);
    for (int i = 0; i < 70000; i++){
        fprintf(f, "11/11/26 10:00:00|IN|S|1|x\n");
    }
    fclose(f);
    pack("-c");
    check(recordCount() == 275, "70000 events collapse to 275 records");
    report(NULL, NULL);
    writeText("testing/out/expect.log", "Total events: 70000\nAlerts: 0\nFlagged: 0\n\nNet stock:\nS 70000\n\nTop items:\nS 70000\n");
    check(sameFile(REPORT_FILE, "testing/out/expect.log"), "runs are expanded in the report");
    result("record count limit", before);
}

int main(){
    //purpose: run every test and print the totals
    //variables: none
    //return: 0 if every check passed, 1 if any failed

    testHeader();
    testDates();
    testEvents();
    testQuantities();
    testLines();
    testSkipLines();
    testEncoding();
    testCollapse();
    testLongRun();
    testSort();
    testArray();
    testReport();
    testFilters();
    testCorrupt();
    testTooMany();

    printf("\n%d checks, %d failures\n", checks, failures);

    if (failures > 0){
        return 1;
    }
    return 0;
}
