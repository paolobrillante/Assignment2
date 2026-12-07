/* packInv.c
 *
 * Author: Nihal Grewal
 * Lab instructor: Sajid Khan
 * Lecture instructor: Ardy RD
 */
#define _POSIX_C_SOURCE 200809L    //for getopt with -std=c99

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>

#include "sharedInv.h"
#include "packInv.h"

void packInventory(int argc, char *argv[]){
    //purpose: read the -i .log file and pack it into the -o .bin file
    //variables: opt - option returned by getopt
    //           input, output - file names from -i and -o
    //           sort, collapse - 1 if -s / -c was given
    //           list - linked list of records read from the log
    //           in, out - the open input and output files
    //return: nothing (errors are printed to stderr)

    char *input = NULL;
    char *output = NULL;
    int sort = 0;
    int collapse = 0;
    int opt;

    //main should run getopt, so start it over
    optind = 1;
    opterr = 0;
    while ((opt = getopt(argc, argv, ":i:o:scue:t:")) != -1){
        if (opt == 'i'){
            input = optarg;
        }
        else if (opt == 'o'){
            output = optarg;
        }
        else if (opt == 's'){
            sort = 1;
        }
        else if (opt == 'c'){
            collapse = 1;
        }
        else if (opt == 'e' || opt == 't'){
            fprintf(stderr, "Error: -%c can only be used with a .bin input file\n", opt);
            return;
        }
        else if (opt == 'u'){
            //usage should be printed by main
        }
        else{
            fprintf(stderr, "Error: bad option -%c\n", optopt);
            return;
        }
    }
    if (input == NULL || output == NULL){
        fprintf(stderr, "Error: packInventory needs -i and -o\n");
        return;
    }

    FILE *in = fopen(input, "r");
    if (in == NULL){
        fprintf(stderr, "Error: could not open %s\n", input);
        return;
    }

    //read the whole log into the list before touching the output file
    List list;
    initList(&list);
    int ok = readLog(in, &list);
    fclose(in);
    if (!ok){
        freeList(&list);
        return;
    }

    //sort first, then collapse (spec order of operations)
    if (sort){
        sortList(&list);
    }
    if (collapse && !collapseList(&list)){
        fprintf(stderr, "Error: out of memory\n");
        freeList(&list);
        return;
    }

    if (list.count > MAX_RECORDS){
        fprintf(stderr, "Error: %d records is more than the %d a .bin file can hold\n", list.count, MAX_RECORDS);
        freeList(&list);
        return;
    }

    FILE *out = fopen(output, "wb");
    if (out == NULL){
        fprintf(stderr, "Error: could not create %s\n", output);
        freeList(&list);
        return;
    }
    ok = writeBinary(out, &list);
    if (fclose(out) != 0){
        ok = 0;
    }
    if (!ok){
        //don't leave half a file behind
        fprintf(stderr, "Error: could not write %s\n", output);
        remove(output);
    }
    else{
        printf("Packed %d records into %s\n", list.count, output);
    }

    freeList(&list);
}

int readLog(FILE *in, List *list){
    //purpose: check the header and add every valid line of the log to the list
    //variables: in - the open log file
    //           list - list to add the records to
    //           line - one line of the file
    //           lineNum - line number (for warnings)
    //           sawHeader - 1 once the header line was found
    //           tooLong - 1 if the line didn't fit in the buffer
    //           c - character used to skip the rest of a long line
    //           rec - record parsed from the line
    //return: 1 if the log was read, 0 if the header was bad or memory ran out

    char line[LINE_SIZE];
    int lineNum = 0;
    int sawHeader = 0;

    while (fgets(line, LINE_SIZE, in) != NULL){
        lineNum++;

        //a line longer than the buffer can't be valid, skip the rest of it
        int tooLong = 0;
        if (strchr(line, '\n') == NULL && !feof(in)){
            tooLong = 1;
            int c = fgetc(in);
            while (c != '\n' && c != EOF){
                c = fgetc(in);
            }
        }
        trimNewline(line);

        if (!tooLong && isBlank(line)){
            continue;
        }

        //the first non-blank line has to be the header
        if (!sawHeader){
            if (tooLong || !checkHeader(line)){
                fprintf(stderr, "Error: log file header is missing or malformed\n");
                return 0;
            }
            sawHeader = 1;
            continue;
        }

        Record rec;
        if (tooLong || !parseLine(line, &rec)){
            fprintf(stderr, "Warning: line %d is malformed, skipped\n", lineNum);
            continue;
        }
        if (!addRecord(list, rec)){
            fprintf(stderr, "Error: out of memory\n");
            return 0;
        }
    }

    if (!sawHeader){
        fprintf(stderr, "Error: log file header is missing or malformed\n");
        return 0;
    }
    return 1;
}

void trimNewline(char *line){
    //purpose: remove the \n (and \r from Windows files) at the end of a line
    //variables: line - the line to change
    //           len - length of the line
    //return: nothing

    size_t len = strlen(line);
    while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')){
        line[len - 1] = '\0';
        len--;
    }
}

int isBlank(char *line){
    //purpose: check if a line is empty or only spaces/tabs
    //variables: line - the line to check
    //           i - index into the line
    //return: 1 if blank, 0 if not

    for (int i = 0; line[i] != '\0'; i++){
        if (!isspace((unsigned char)line[i])){
            return 0;
        }
    }
    return 1;
}

int checkHeader(char *line){
    //purpose: check the header line matches exactly
    //variables: line - first line of the log (newline already removed)
    //return: 1 if it is the header, 0 if not

    return strcmp(line, HEADER_LINE) == 0;
}

int parseLine(char *line, Record *rec){
    //purpose: split a line into its 5 fields and check each one
    //variables: line - the line (gets cut up with '\0's, so rec points into it)
    //           rec - record to fill in (sku and note are NOT copied yet)
    //           fields - start of each of the 5 fields
    //           count - number of fields found
    //           i - index into the line
    //           skuLen, noteLen - lengths of the sku and note
    //return: 1 if the line is valid, 0 if it is malformed

    char *fields[5];
    int count = 1;
    fields[0] = line;

    //cut the line at every '|'
    for (int i = 0; line[i] != '\0'; i++){
        if (line[i] == '|'){
            if (count == 5){
                return 0;    //too many fields
            }
            line[i] = '\0';
            fields[count] = line + i + 1;
            count++;
        }
    }
    if (count != 5){
        return 0;            //too few fields
    }

    if (!parseDateTime(fields[0], &(*rec).timestamp)){
        return 0;
    }
    if (!parseEvent(fields[1], &(*rec).even)){
        return 0;
    }

    size_t skuLen = strlen(fields[2]);
    if (skuLen < 1 || skuLen > MAX_SKU_LEN){
        return 0;
    }

    if (!parseQuantity(fields[3], &(*rec).quantity)){
        return 0;
    }
    //ALERT events always have quantity 0
    if (((*rec).even & TYPE_BITS) == ALERT && (*rec).quantity != 0){
        return 0;
    }

    size_t noteLen = strlen(fields[4]);
    if (noteLen < 1 || noteLen > MAX_NOTE_LEN){
        return 0;
    }

    (*rec).sku = fields[2];
    //a single hyphen means no note, stored as an empty note
    if (strcmp(fields[4], "-") == 0){
        (*rec).note = fields[4] + 1;
    }
    else{
        (*rec).note = fields[4];
    }
    return 1;
}

int parseDateTime(char *text, unsigned int *timestamp){
    //purpose: turn "dd/mm/yy hh:mm:ss" into unix seconds
    //variables: text - the datetime field
    //           timestamp - where the result goes
    //           pattern - what each character must be (d = digit)
    //           i - index into the text
    //           day, month, year, hour, min, sec - the parts of the date
    //return: 1 if the date and time are valid, 0 if not

    char *pattern = "dd/dd/dd dd:dd:dd";
    if (strlen(text) != strlen(pattern)){
        return 0;
    }
    for (int i = 0; pattern[i] != '\0'; i++){
        if (pattern[i] == 'd'){
            if (!isdigit((unsigned char)text[i])){
                return 0;
            }
        }
        else if (text[i] != pattern[i]){
            return 0;
        }
    }

    int day = (text[0] - '0') * 10 + (text[1] - '0');
    int month = (text[3] - '0') * 10 + (text[4] - '0');
    int year = 2000 + (text[6] - '0') * 10 + (text[7] - '0');
    int hour = (text[9] - '0') * 10 + (text[10] - '0');
    int min = (text[12] - '0') * 10 + (text[13] - '0');
    int sec = (text[15] - '0') * 10 + (text[16] - '0');

    if (month < 1 || month > 12 || day < 1 || day > daysInMonth(month, year)){
        return 0;
    }
    if (hour > 23 || min > 59 || sec > 59){
        return 0;
    }

    *timestamp = toUnixTime(year, month, day, hour, min, sec);
    return 1;
}

int daysInMonth(int month, int year){
    //purpose: number of days in a month, counting leap years
    //variables: month - 1 to 12
    //           year - full year (e.g. 2026)
    //           days - days in each month of a normal year
    //return: days in that month

    int days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2 && ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0)){
        return 29;
    }
    return days[month - 1];
}

unsigned int toUnixTime(int year, int month, int day, int hour, int min, int sec){
    //purpose: seconds since 01/01/1970 00:00:00 UTC
    //         (done by hand instead of mktime, which uses the local time zone)
    //variables: year, month, day, hour, min, sec - the date and time
    //           days - whole days since 01/01/1970
    //           y, m - loop counters for years and months
    //return: the unix timestamp

    unsigned long days = 0;
    for (int y = 1970; y < year; y++){
        if ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0){
            days = days + 366;
        }
        else{
            days = days + 365;
        }
    }
    for (int m = 1; m < month; m++){
        days = days + daysInMonth(m, year);
    }
    days = days + day - 1;

    return (unsigned int)(days * 86400 + hour * 3600 + min * 60 + sec);
}

int parseEvent(char *text, unsigned char *event){
    //purpose: turn IN, OUT, ADJ or ALERT (maybe followed by one *) into the event byte
    //variables: text - the event field (the * is removed from it)
    //           event - where the event byte goes
    //           len - length of the field
    //           flagged - 1 if the field ended in *
    //           type - IN, OUT, ADJ or ALERT
    //return: 1 if valid, 0 if not

    size_t len = strlen(text);
    int flagged = 0;
    if (len > 1 && text[len - 1] == '*'){
        flagged = 1;
        text[len - 1] = '\0';
    }

    int type;
    if (strcmp(text, "IN") == 0){
        type = IN;
    }
    else if (strcmp(text, "OUT") == 0){
        type = OUT;
    }
    else if (strcmp(text, "ADJ") == 0){
        type = ADJ;
    }
    else if (strcmp(text, "ALERT") == 0){
        type = ALERT;
    }
    else{
        return 0;
    }

    *event = (unsigned char)type;
    if (flagged){
        *event = *event | FLAG_BIT;
    }
    return 1;
}

int parseQuantity(char *text, char *quantity){
    //purpose: turn the quantity field into a signed 8 bit number
    //variables: text - the quantity field
    //           quantity - where the number goes
    //           i - index into the text
    //           negative - 1 if the number starts with -
    //           value - the number so far
    //return: 1 if it is a whole number from -128 to 127, 0 if not

    int i = 0;
    int negative = 0;
    long value = 0;

    if (text[0] == '-'){
        negative = 1;
        i = 1;
    }
    if (text[i] == '\0'){
        return 0;    //no digits
    }
    for (; text[i] != '\0'; i++){
        if (!isdigit((unsigned char)text[i])){
            return 0;
        }
        value = value * 10 + (text[i] - '0');
        if (value > 1000){
            return 0;    //way out of range, stop before it can overflow
        }
    }
    if (negative){
        value = -value;
    }
    if (value < MIN_QUANTITY || value > MAX_QUANTITY){
        return 0;
    }

    *quantity = (char)value;
    return 1;
}

void initList(List *list){
    //purpose: start an empty list
    //variables: list - the list
    //return: nothing

    (*list).head = NULL;
    (*list).tail = NULL;
    (*list).count = 0;
}

char *copyString(char *text){
    //purpose: make a copy of a string on the heap (strdup isn't in c99)
    //variables: text - string to copy
    //           copy - the new string
    //return: the copy, or NULL if malloc failed

    char *copy = malloc(strlen(text) + 1);
    if (copy != NULL){
        strcpy(copy, text);
    }
    return copy;
}

int addRecord(List *list, Record rec){
    //purpose: copy a record onto the end of the list
    //variables: list - the list
    //           rec - record to add (its sku and note get copied)
    //           node - the new node
    //return: 1 if added, 0 if malloc failed

    Node *node = malloc(sizeof(Node));
    if (node == NULL){
        return 0;
    }
    (*node).rec = rec;
    (*node).rec.sku = copyString(rec.sku);
    (*node).rec.note = copyString(rec.note);
    (*node).next = NULL;
    if ((*node).rec.sku == NULL || (*node).rec.note == NULL){
        free((*node).rec.sku);
        free((*node).rec.note);
        free(node);
        return 0;
    }

    if ((*list).tail == NULL){
        (*list).head = node;
    }
    else{
        (*(*list).tail).next = node;
    }
    (*list).tail = node;
    (*list).count++;
    return 1;
}

void freeList(List *list){
    //purpose: free every node and its strings
    //variables: list - the list
    //           cur - node being freed
    //           next - node after it
    //return: nothing

    Node *cur = (*list).head;
    while (cur != NULL){
        Node *next = (*cur).next;
        free((*cur).rec.sku);
        free((*cur).rec.note);
        free(cur);
        cur = next;
    }
    initList(list);

}

void sortList(List *list){
    //purpose: sort the list by timestamp, oldest first
    //variables: list - the list
    //           cur - used to find the new tail
    //return: nothing

    (*list).head = mergeSort((*list).head);

    //the tail moved, walk to the end to find it
    Node *cur = (*list).head;
    (*list).tail = NULL;
    while (cur != NULL){
        (*list).tail = cur;
        cur = (*cur).next;
    }
}

Node *mergeSort(Node *head){
    //purpose: merge sort a linked list by timestamp (stable, O(n log n))
    //variables: head - first node of the list
    //           slow, fast - used to find the middle
    //           second - first node of the second half
    //return: first node of the sorted list

    if (head == NULL || (*head).next == NULL){
        return head;
    }

    //fast moves 2 for every 1 slow moves, so slow stops in the middle
    Node *slow = head;
    Node *fast = (*head).next;
    while (fast != NULL && (*fast).next != NULL){
        slow = (*slow).next;
        fast = (*(*fast).next).next;
    }
    Node *second = (*slow).next;
    (*slow).next = NULL;

    return mergeLists(mergeSort(head), mergeSort(second));
}

Node *mergeLists(Node *a, Node *b){
    //purpose: merge two sorted lists into one sorted list
    //variables: a, b - the sorted lists
    //           start - dummy node in front of the result
    //           end - last node of the result so far
    //return: first node of the merged list

    Node start;
    Node *end = &start;

    while (a != NULL && b != NULL){
        //<= keeps equal timestamps in their original order
        if ((*a).rec.timestamp <= (*b).rec.timestamp){
            (*end).next = a;
            a = (*a).next;
        }
        else{
            (*end).next = b;
            b = (*b).next;
        }
        end = (*end).next;
    }
    if (a != NULL){
        (*end).next = a;
    }
    else{
        (*end).next = b;
    }
    return start.next;
}

int sameEvent(Record *a, Record *b){
    //purpose: check if two records can be collapsed together
    //         (same date, event, flag, sku, quantity and note)
    //variables: a, b - the records
    //return: 1 if they match, 0 if not

    //timestamp / 86400 is the day, so the time of day doesn't have to match
    return (*a).timestamp / 86400 == (*b).timestamp / 86400
        && (*a).even == (*b).even
        && (*a).quantity == (*b).quantity
        && strcmp((*a).sku, (*b).sku) == 0
        && strcmp((*a).note, (*b).note) == 0;
}

int collapseList(List *list){
    //purpose: join matching records that are next to each other into runs
    //         (up to MAX_RUN each), keeping the earliest timestamp
    //variables: list - the list
    //           cur - first node of the run being built
    //           gone - matching node being absorbed into cur
    //           last - last node kept, becomes the new tail
    //           kept - number of nodes left in the list
    //           run - number of events in the current run
    //           earliest - earliest timestamp in the current run
    //           newNote - [count byte][old note]
    //return: 1 if done, 0 if malloc failed

    Node *cur = (*list).head;
    Node *last = NULL;
    int kept = 0;

    while (cur != NULL){
        int run = 1;
        unsigned int earliest = (*cur).rec.timestamp;

        //absorb the matching nodes right after cur
        while ((*cur).next != NULL && run < MAX_RUN && sameEvent(&(*cur).rec, &(*(*cur).next).rec)){
            Node *gone = (*cur).next;
            if ((*gone).rec.timestamp < earliest){
                earliest = (*gone).rec.timestamp;
            }
            (*cur).next = (*gone).next;
            free((*gone).rec.sku);
            free((*gone).rec.note);
            free(gone);
            run++;
        }

        //a run of 1 stays a normal single event
        if (run > 1){
            //run is 2..255 so the count byte is never '\0'
            char *newNote = malloc(strlen((*cur).rec.note) + 2);
            if (newNote == NULL){
                return 0;
            }
            newNote[0] = (char)run;
            strcpy(newNote + 1, (*cur).rec.note);
            free((*cur).rec.note);
            (*cur).rec.note = newNote;
            (*cur).rec.even = (*cur).rec.even | RUN_BIT;
            (*cur).rec.timestamp = earliest;
        }

        last = cur;
        kept++;
        cur = (*cur).next;
    }

    (*list).tail = last;
    (*list).count = kept;
    return 1;
}

void writeU16(FILE *out, unsigned int value){
    //purpose: write 2 bytes, most significant first (big-endian)
    //variables: out - the file
    //           value - number to write
    //return: nothing

    fputc((value >> 8) & 0xFF, out);
    fputc(value & 0xFF, out);
}

void writeU32(FILE *out, unsigned int value){
    //purpose: write 4 bytes, most significant first (big-endian)
    //variables: out - the file
    //           value - number to write
    //return: nothing

    fputc((value >> 24) & 0xFF, out);
    fputc((value >> 16) & 0xFF, out);
    fputc((value >> 8) & 0xFF, out);
    fputc(value & 0xFF, out);
}

int writeBinary(FILE *out, List *list){
    //purpose: write the 8 byte header and then every record
    //variables: out - the open .bin file
    //           list - the records
    //           cur - node being written
    //           skuLen, noteLen - lengths written before the sku and note
    //return: 1 if everything was written, 0 if there was a write error

    //header: INVP, version, record count, version flag
    fwrite(INVP, 1, 4, out);
    fputc(VERSION, out);
    writeU16(out, (unsigned int)(*list).count);
    fputc(0, out);

    Node *cur = (*list).head;
    while (cur != NULL){
        size_t skuLen = strlen((*cur).rec.sku);
        size_t noteLen = strlen((*cur).rec.note);

        writeU32(out, (*cur).rec.timestamp);
        fputc((*cur).rec.even, out);
        fputc((unsigned char)(*cur).rec.quantity, out);
        fputc((int)skuLen, out);
        fwrite((*cur).rec.sku, 1, skuLen, out);
        fputc((int)noteLen, out);
        fwrite((*cur).rec.note, 1, noteLen, out);

        cur = (*cur).next;
    }

    return !ferror(out);
}