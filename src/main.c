#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>
#include <errno.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

typedef int8_t i8;
typedef int16_t i16;
typedef int32_t i32;
typedef int64_t i64;

typedef u8 char8;
typedef u16 char16;

typedef i8 bool8;
typedef i32 bool32;

typedef size_t usize;
typedef ptrdiff_t isize;

typedef float f32;
typedef double f64;

#define global static 
#define internal static 
#define local_persist static 

typedef struct Record {
  i32 eventA, eventB, eventSum;
}Record;

#define RECORD_PRECISION ((i32)32767)


Record record_get_random(void) {
  Record result;
  i32 eventJoin;
  i32 joinRandom = rand();
  result.eventA = (i32)((i32)rand() % RECORD_PRECISION);
  result.eventB = (i32)((i32)rand() % RECORD_PRECISION);
  eventJoin = ((result.eventA + result.eventB) > RECORD_PRECISION) 
    ? (RECORD_PRECISION) 
    : ((joinRandom % (result.eventA + result.eventB)));
  result.eventSum = result.eventA + result.eventB - eventJoin;
  //printf("randomized: a: %d, b: %d, i: %d, s: %d\n", result.eventA, result.eventB, eventJoin, result.eventSum);
  return result;
};

inline void print_record(Record record) {
  printf("A: %.2lf, B: %.2lf, Sum: %.2lf\n", 
         (f32)record.eventA/(f32)(RECORD_PRECISION),
         (f32)record.eventB/(f32)(RECORD_PRECISION),
         (f32)record.eventSum/(f32)(RECORD_PRECISION));
};

#define RECORDS_PER_PAGE (8)
#define PAGE_SIZE ((RECORDS_PER_PAGE) * sizeof(Record))

typedef struct Page {
  Record records[RECORDS_PER_PAGE];
}Page;


int main(int argc, char** argv) {
  i32 i, j, k;
  Record someRecords[100];
  Record someCleanRecords[100] = {0};
  FILE* db;
  srand((unsigned int)2137);
  for (i = 0;i < 10; ++i) {
    someRecords[i] = record_get_random();
    print_record(someRecords[i]);
  }
  db = fopen("database.bin", "ab+");
  if (!db) {
    printf("opening the file failed\n");
    return 1;
  }
  fwrite((void*)someRecords, sizeof(Record), 64, db);
  fclose(db);
  db = fopen("database.bin", "ab+");
  if (fseek(db, sizeof(Record) * 2, SEEK_SET) != 0) {
    printf("how\n");
    return 1;
  }
  fread(someCleanRecords, sizeof(Record), 5, db);
  for (i = 0;i < 5;++i) {
    printf("%d::", i);
    print_record(someCleanRecords[i]);
  }
  fclose(db);
  return 0;
}
