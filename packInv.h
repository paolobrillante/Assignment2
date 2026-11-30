/* packInv.h
 *
 * Author: Nihal Grewal
 * Lab instructor: Sajid Khan
 * Lecture instructor: Ardy RD
 */
#ifndef packInv_h
#define packInv_h

#include <stdio.h>
#include "sharedInv.h"

#define HEADER_LINE "<datetime>|<event>|<item>|<quantity>|<note>"
#define LINE_SIZE 1024        //longest valid line is about 350 bytes
#define MAX_RUN 255           //most events one collapsed record can hold
#define MAX_RECORDS 65535     //record count is 2 bytes in the file header

//event byte bits
#define TYPE_BITS 0x03        //bits 0-1: IN, OUT, ADJ or ALERT
#define FLAG_BIT 0x04         //bit 2: flagged for review
#define RUN_BIT 0x08          //bit 3: record holds a run of events
#define RESERVED_BITS 0xF0    //bits 4-7: must be zero

//one record in the linked list (the list is only used while packing)
typedef struct Node{
    Record rec;
    struct Node *next;
}Node;

//the linked list: tail lets us add to the end in O(1)
typedef struct{
    Node *head;
    Node *tail;
    int count;
}List;

//reading the log
int readLog(FILE *in, List *list);
void trimNewline(char *line);
int isBlank(char *line);
int checkHeader(char *line);
int parseLine(char *line, Record *rec);
int parseDateTime(char *text, unsigned int *timestamp);
int parseEvent(char *text, unsigned char *event);
int parseQuantity(char *text, char *quantity);
int daysInMonth(int month, int year);
unsigned int toUnixTime(int year, int month, int day, int hour, int min, int sec);

//linked list
void initList(List *list);
int addRecord(List *list, Record rec);
void freeList(List *list);
void sortList(List *list);
Node *mergeSort(Node *head);
Node *mergeLists(Node *a, Node *b);
int sameEvent(Record *a, Record *b);
int collapseList(List *list);
char *copyString(char *text);

//writing the binary file
int writeBinary(FILE *out, List *list);
void writeU16(FILE *out, unsigned int value);
void writeU32(FILE *out, unsigned int value);

#endif