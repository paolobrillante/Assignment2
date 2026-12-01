/* readInv.h
 *
 * Author: <TODO: your name here>
 * Lab instructor: <TODO: Your lab instructor's name here>
 * Lecture instructor: <TODO: Your lecture instructor's name here>
 */

#ifndef readInv_h
#define readInv_h

#include "sharedInv.h"

typedef struct{
    Record *recs;
    size_t count;
    size_t cap;
} RecordArray;

#endif 
