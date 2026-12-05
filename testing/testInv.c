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


