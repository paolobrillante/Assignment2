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

    return 0;
}

int parseQuantity(char *text, char *quantity){
    //purpose: turn the quantity field into a signed 8 bit number
    //variables: text - the quantity field
    //           quantity - where the number goes
    //           i - index into the text
    //           negative - 1 if the number starts with -
    //           value - the number so far
    //return: 1 if it is a whole number from -128 to 127, 0 if not

    return 0;
}

void initList(List *list){
    //purpose: start an empty list
    //variables: list - the list
    //return: nothing

}

char *copyString(char *text){
    //purpose: make a copy of a string on the heap (strdup isn't in c99)
    //variables: text - string to copy
    //           copy - the new string
    //return: the copy, or NULL if malloc failed

    return NULL;
}

int addRecord(List *list, Record rec){
    //purpose: copy a record onto the end of the list
    //variables: list - the list
    //           rec - record to add (its sku and note get copied)
    //           node - the new node
    //return: 1 if added, 0 if malloc failed

    return 0;
}

void freeList(List *list){
    //purpose: free every node and its strings
    //variables: list - the list
    //           cur - node being freed
    //           next - node after it
    //return: nothing

}

void sortList(List *list){
    //purpose: sort the list by timestamp, oldest first
    //variables: list - the list
    //           cur - used to find the new tail
    //return: nothing

}

Node *mergeSort(Node *head){
    //purpose: merge sort a linked list by timestamp (stable, O(n log n))
    //variables: head - first node of the list
    //           slow, fast - used to find the middle
    //           second - first node of the second half
    //return: first node of the sorted list

    return NULL;
}

Node *mergeLists(Node *a, Node *b){
    //purpose: merge two sorted lists into one sorted list
    //variables: a, b - the sorted lists
    //           start - dummy node in front of the result
    //           end - last node of the result so far
    //return: first node of the merged list

    return NULL;
}

int sameEvent(Record *a, Record *b){
    //purpose: check if two records can be collapsed together
    //         (same date, event, flag, sku, quantity and note)
    //variables: a, b - the records
    //return: 1 if they match, 0 if not

    return 0;
}

int collapseList(List *list){
    //purpose: merge runs of matching records next to each other into one record
    //         (at most 255 per record). The run count goes in front of the note.
    //variables: list - the list
    //           cur - first node of the run
    //           next - node being compared with cur
    //           run - number of events in the run so far
    //           note - the new note (count byte + old note)
    //return: 1 if done, 0 if malloc failed

    return 0;
}

void writeU16(FILE *out, unsigned int value){
    //purpose: write 2 bytes, most significant first (big-endian)
    //variables: out - the file
    //           value - number to write
    //return: nothing

}

void writeU32(FILE *out, unsigned int value){
    //purpose: write 4 bytes, most significant first (big-endian)
    //variables: out - the file
    //           value - number to write
    //return: nothing

}

int writeBinary(FILE *out, List *list){
    //purpose: write the 8 byte header and then every record
    //variables: out - the open .bin file
    //           list - the records
    //           cur - node being written
    //           skuLen, noteLen - lengths written before the sku and note
    //return: 1 if everything was written, 0 if there was a write error

    return 0;
}
