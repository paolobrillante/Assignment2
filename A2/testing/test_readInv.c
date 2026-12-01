/* test_readInv.c
 * Tests readOneRecord indirectly through loadRecords.
 * Build and run from the project folder: make test_readInv
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "readInv.h"

#define TMP_FILE "tmp_test.bin"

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

/* Writes raw bytes to TMP_FILE */
static void writeRaw(const unsigned char *bytes, size_t n)
{
    FILE *fp = fopen(TMP_FILE, "wb");
    if (fp == NULL) {
        perror(TMP_FILE);
        exit(EXIT_FAILURE);
    }
    fwrite(bytes, 1, n, fp);
    fclose(fp);
}

/* Builds a valid 8-byte header with the given record count,
 * followed by the record bytes, then loads the file. */
static int loadWithHeader(unsigned char count, const unsigned char *rec,
                          size_t recLen, RecordArray *arr)
{
    unsigned char file[600];
    file[0] = 'I'; file[1] = 'N'; file[2] = 'V'; file[3] = 'P';
    file[4] = 1;               /* version */
    file[5] = 0; file[6] = count;  /* record count, big-endian */
    file[7] = 0;               /* version flag */
    memcpy(file + 8, rec, recLen);
    writeRaw(file, 8 + recLen);
    return loadRecords(TMP_FILE, arr);
}

int main(void)
{
    RecordArray arr;
    int rc;

    /* ---- the spec's example: OUT, SKU2003, qty 5, note "sale" ---- */
    unsigned char good[] = {
        0x6A, 0xF4, 0xE8, 0xAF, 0x01, 0x05, 0x07,
        'S','K','U','2','0','0','3', 0x04, 's','a','l','e'
    };
    rc = loadWithHeader(1, good, sizeof good, &arr);
    check(rc == 0, "valid record loads");
    if (rc == 0) {
        check(arr.count == 1, "valid: one record");
        check(arr.recs[0].timestamp == 0x6AF4E8AFu, "valid: timestamp big-endian");
        check(arr.recs[0].even == 0x01, "valid: event byte");
        check(arr.recs[0].quantity == 5, "valid: quantity");
        check(strcmp(arr.recs[0].sku, "SKU2003") == 0, "valid: sku");
        check(strcmp(arr.recs[0].note, "sale") == 0, "valid: note");
        freeRecords(&arr);
    }

    /* ---- negative quantity (0xFE = -2) ---- */
    unsigned char neg[] = {
        0x00, 0x00, 0x00, 0x01, 0x02, 0xFE, 0x01,
        'A', 0x01, 'x'
    };
    rc = loadWithHeader(1, neg, sizeof neg, &arr);
    check(rc == 0 && arr.recs[0].quantity == -2, "negative quantity");
    if (rc == 0) freeRecords(&arr);

    /* ---- collapsed record: event byte 0x09, note = count byte 3 + "sale" ---- */
    unsigned char run[] = {
        0x6A, 0xF4, 0xE8, 0xAF, 0x09, 0x05, 0x07,
        'S','K','U','2','0','0','3', 0x05, 0x03, 's','a','l','e'
    };
    rc = loadWithHeader(1, run, sizeof run, &arr);
    check(rc == 0, "collapsed record loads");
    if (rc == 0) {
        check(arr.recs[0].even == 0x09, "collapsed: event byte");
        check((unsigned char)arr.recs[0].note[0] == 3, "collapsed: count is raw byte 3");
        freeRecords(&arr);
    }

    /* ---- empty note on a normal record is allowed ---- */
    unsigned char emptyNote[] = {
        0x00, 0x00, 0x00, 0x01, 0x03, 0x00, 0x01,
        'A', 0x00
    };
    rc = loadWithHeader(1, emptyNote, sizeof emptyNote, &arr);
    check(rc == 0, "empty note accepted");
    if (rc == 0) freeRecords(&arr);

    /* ---- longest allowed SKU (64) ---- */
    unsigned char longSku[8 + 64 + 1];
    memset(longSku, 0, sizeof longSku);
    longSku[4] = 0x00; longSku[5] = 0x01; longSku[6] = 64;
    memset(longSku + 7, 'A', 64);
    longSku[7 + 64] = 0x00;                       /* note length 0 */
    rc = loadWithHeader(1, longSku, 7 + 64 + 1, &arr);
    check(rc == 0, "64-byte sku accepted");
    if (rc == 0) freeRecords(&arr);

    /* ================= failure cases: must return -1 ================= */

    /* reserved bit set (0xF1) */
    unsigned char reserved[] = {
        0x00, 0x00, 0x00, 0x01, 0xF1, 0x01, 0x01, 'A', 0x00
    };
    rc = loadWithHeader(1, reserved, sizeof reserved, &arr);
    check(rc == -1 && arr.recs == NULL, "reserved bits set -> rejected");

    /* just one reserved bit (bit 4 = 0x10) */
    unsigned char reserved2[] = {
        0x00, 0x00, 0x00, 0x01, 0x10, 0x01, 0x01, 'A', 0x00
    };
    rc = loadWithHeader(1, reserved2, sizeof reserved2, &arr);
    check(rc == -1, "single reserved bit -> rejected");

    /* SKU length 0 */
    unsigned char sku0[] = {
        0x00, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00
    };
    rc = loadWithHeader(1, sku0, sizeof sku0, &arr);
    check(rc == -1, "sku length 0 -> rejected");

    /* SKU length 65 */
    unsigned char sku65[7 + 65 + 1];
    memset(sku65, 'A', sizeof sku65);
    sku65[0] = 0; sku65[1] = 0; sku65[2] = 0; sku65[3] = 1;
    sku65[4] = 0; sku65[5] = 1; sku65[6] = 65;
    sku65[7 + 65] = 0;
    rc = loadWithHeader(1, sku65, sizeof sku65, &arr);
    check(rc == -1, "sku length 65 -> rejected");

    /* truncated: file ends in the middle of the fixed bytes */
    unsigned char cutFixed[] = { 0x6A, 0xF4, 0xE8 };
    rc = loadWithHeader(1, cutFixed, sizeof cutFixed, &arr);
    check(rc == -1, "truncated fixed bytes -> rejected");

    /* truncated: SKU says 7 bytes but only 3 are there */
    unsigned char cutSku[] = {
        0x00, 0x00, 0x00, 0x01, 0x00, 0x01, 0x07, 'S', 'K', 'U'
    };
    rc = loadWithHeader(1, cutSku, sizeof cutSku, &arr);
    check(rc == -1, "truncated sku -> rejected");

    /* truncated: no note length byte */
    unsigned char noNoteLen[] = {
        0x00, 0x00, 0x00, 0x01, 0x00, 0x01, 0x01, 'A'
    };
    rc = loadWithHeader(1, noNoteLen, sizeof noNoteLen, &arr);
    check(rc == -1, "missing note length -> rejected");

    /* truncated: note says 4 bytes but only 2 are there */
    unsigned char cutNote[] = {
        0x00, 0x00, 0x00, 0x01, 0x00, 0x01, 0x01, 'A', 0x04, 's', 'a'
    };
    rc = loadWithHeader(1, cutNote, sizeof cutNote, &arr);
    check(rc == -1, "truncated note -> rejected");

    /* collapsed record with note length 0 (no room for the count) */
    unsigned char runNoNote[] = {
        0x00, 0x00, 0x00, 0x01, 0x08, 0x01, 0x01, 'A', 0x00
    };
    rc = loadWithHeader(1, runNoNote, sizeof runNoNote, &arr);
    check(rc == -1, "collapsed, empty note -> rejected");

    /* collapsed record with run count 0 */
    unsigned char runZero[] = {
        0x00, 0x00, 0x00, 0x01, 0x08, 0x01, 0x01, 'A', 0x02, 0x00, 'x'
    };
    rc = loadWithHeader(1, runZero, sizeof runZero, &arr);
    check(rc == -1, "collapsed, count 0 -> rejected");

    /* header says 2 records, file has 1 */
    rc = loadWithHeader(2, good, sizeof good, &arr);
    check(rc == -1, "count larger than records -> rejected");

    /* header says 1 record, file has extra bytes after it */
    unsigned char extra[sizeof good + 1];
    memcpy(extra, good, sizeof good);
    extra[sizeof good] = 0xFF;
    rc = loadWithHeader(1, extra, sizeof extra, &arr);
    check(rc == -1, "trailing bytes -> rejected");

    /* header problems (written raw) */
    unsigned char badMagic[] = { 'X','N','V','P', 1, 0, 0, 0 };
    writeRaw(badMagic, sizeof badMagic);
    check(loadRecords(TMP_FILE, &arr) == -1, "bad magic -> rejected");

    unsigned char badVersion[] = { 'I','N','V','P', 2, 0, 0, 0 };
    writeRaw(badVersion, sizeof badVersion);
    check(loadRecords(TMP_FILE, &arr) == -1, "bad version -> rejected");

    unsigned char shortHdr[] = { 'I','N','V' };
    writeRaw(shortHdr, sizeof shortHdr);
    check(loadRecords(TMP_FILE, &arr) == -1, "short header -> rejected");

    /* zero records is a valid, empty file */
    unsigned char empty[] = { 'I','N','V','P', 1, 0, 0, 0 };
    writeRaw(empty, sizeof empty);
    rc = loadRecords(TMP_FILE, &arr);
    check(rc == 0 && arr.count == 0, "zero records -> ok, empty");
    if (rc == 0) freeRecords(&arr);

    check(loadRecords("does_not_exist.bin", &arr) == -1, "missing file -> rejected");

    remove(TMP_FILE);
    printf("\n%d passed, %d failed\n", passed, failed);
    return failed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}