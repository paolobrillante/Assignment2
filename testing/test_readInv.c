#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "readInv.h"

#define TMP_BIN    "tmp_test.bin"
#define TMP_REPORT "tmp_report.txt"
#define SKU7       'S','K','U','2','0','0','3'

static int passed = 0;
static int failed = 0;

static void check(int condition, const char *name)
{
    if (condition) {
        passed++;
        printf("PASS: %s\n", name);
    } else {
        failed++;
        printf("FAIL: %s\n", name);
    }
}

/* Writes the 8-byte header (with the given record count) plus the
 * record bytes to TMP_BIN, then loads it. */
static int loadBytes(unsigned char count, const unsigned char *rec,
                     size_t len, RecordArray *arr)
{
    unsigned char head[8] = {'I', 'N', 'V', 'P', 1, 0, 0, 0};
    FILE *fp = fopen(TMP_BIN, "wb");

    head[6] = count;
    fwrite(head, 1, 8, fp);
    fwrite(rec, 1, len, fp);
    fclose(fp);
    return loadRecords(TMP_BIN, arr);
}

/* Prints the report for arr into buf. */
static void getReport(RecordArray *arr, char *buf, size_t size)
{
    FILE *fp = fopen(TMP_REPORT, "w");
    size_t n;

    printReport(arr, fp, -1, -1);
    fclose(fp);
    fp = fopen(TMP_REPORT, "r");
    n = fread(buf, 1, size - 1, fp);
    buf[n] = '\0';
    fclose(fp);
}

int main(void)
{
    RecordArray arr;
    char report[512];
    int rc;

    /* the spec's example: OUT, SKU2003, qty 5, note "sale" */
    unsigned char good[] = {
        0x6A, 0xF4, 0xE8, 0xAF, 0x01, 0x05, 0x07, SKU7,
        0x04, 's', 'a', 'l', 'e'
    };
    rc = loadBytes(1, good, sizeof good, &arr);
    check(rc == 0 && arr.count == 1 &&
          arr.recs[0].timestamp == 0x6AF4E8AFu &&
          arr.recs[0].quantity == 5 &&
          strcmp(arr.recs[0].sku, "SKU2003") == 0 &&
          strcmp(arr.recs[0].note, "sale") == 0,
          "valid record loads correctly");
    if (rc == 0) freeRecords(&arr);

    /* reserved bits set */
    unsigned char reserved[] = {
        0, 0, 0, 1, 0xF1, 1, 1, 'A', 0
    };
    check(loadBytes(1, reserved, sizeof reserved, &arr) == -1,
          "reserved bits set -> rejected");

    /* file ends in the middle of the SKU */
    unsigned char cut[] = { 0, 0, 0, 1, 0, 1, 7, 'S', 'K' };
    check(loadBytes(1, cut, sizeof cut, &arr) == -1,
          "truncated record -> rejected");

    /* extra byte after the last record */
    unsigned char extra[sizeof good + 1];
    memcpy(extra, good, sizeof good);
    extra[sizeof good] = 0xFF;
    check(loadBytes(1, extra, sizeof extra, &arr) == -1,
          "trailing bytes -> rejected");

    /* bad magic */
    unsigned char bad[8] = {'X', 'N', 'V', 'P', 1, 0, 0, 0};
    FILE *fp = fopen(TMP_BIN, "wb");
    fwrite(bad, 1, 8, fp);
    fclose(fp);
    check(loadRecords(TMP_BIN, &arr) == -1, "bad magic -> rejected");

    /* report: IN 45, OUT 10, ADJ -2 -> net 33, moved 53 */
    unsigned char three[] = {
        0, 0, 0, 1, 0x00, 45, 7, SKU7, 1, 'x',
        0, 0, 0, 2, 0x01, 10, 7, SKU7, 1, 'x',
        0, 0, 0, 3, 0x02, 0xFE, 7, SKU7, 1, 'x'
    };
    rc = loadBytes(3, three, sizeof three, &arr);
    if (rc == 0) {
        getReport(&arr, report, sizeof report);
        check(strcmp(report,
              "Total events: 3\nAlerts: 0\nFlagged: 0\n"
              "Net stock:\nSKU2003 33\nTop items:\nSKU2003 53\n") == 0,
              "report: spec example (net 33, moved 53)");
        freeRecords(&arr);
    } else {
        check(0, "report: spec example (net 33, moved 53)");
    }

    /* report: collapsed OUT 5, run of 3 -> 3 events, net -15 */
    unsigned char run[] = {
        0, 0, 0, 1, 0x09, 5, 7, SKU7, 5, 3, 's', 'a', 'l', 'e'
    };
    rc = loadBytes(1, run, sizeof run, &arr);
    if (rc == 0) {
        getReport(&arr, report, sizeof report);
        check(strstr(report, "Total events: 3\n") != NULL &&
              strstr(report, "SKU2003 -15\n") != NULL,
              "report: collapsed run counts as 3 events");
        freeRecords(&arr);
    } else {
        check(0, "report: collapsed run counts as 3 events");
    }

    remove(TMP_BIN);
    remove(TMP_REPORT);
    printf("\n%d passed, %d failed\n", passed, failed);
    return failed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}