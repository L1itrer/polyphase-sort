#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include <assert.h>
#include <time.h>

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

#define TRUE 0x1
#define FALSE 0x0

typedef size_t usize;
typedef ptrdiff_t isize;

typedef float f32;
typedef double f64;

#define global static 
#define internal static 
#define local_persist static 

usize file_get_size(FILE* file)
{
  long result = 0;
  fseek(file, 0, SEEK_END);
  result = ftell(file);
  rewind(file);
  return result;
}

FILE* file_open(const char* path)
{
  FILE* stream = fopen(path, "rb+");
  if (stream == NULL)
  {
    stream = fopen(path, "ab");
    fclose(stream);
    stream = fopen(path, "rb+");
  }
  return stream;
}

#define TAPES \
TAPE_DEF(MAIN_DATABASE, "database.bin") \
TAPE_DEF(TAPE_1, "tape1.bin") \
TAPE_DEF(TAPE_2, "tape2.bin") \
TAPE_DEF(TAPE_3, "tape3.bin") \
TAPE_DEF(__TAPE_COUNT, "4269") \
TAPE_DEF(TAPE_INVALID, "2137")

typedef enum TapeKind {
  #define TAPE_DEF(e, str) e, 
  TAPES
  #undef TAPE_DEF
}TapeKind;

const char* tape_str[] = {
  #define TAPE_DEF(e, str) str, 
  TAPES
  #undef TAPE_DEF
};
#undef TAPES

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

inline Record record_get_invalid(void) {
  return (Record) {.eventA = -1, .eventB = -1, .eventSum = -1 };
}

inline void record_print(Record record) {
  printf("A: %.2lf, B: %.2lf, Sum: %.2lf\n", 
         (f32)record.eventA/(f32)(RECORD_PRECISION),
         (f32)record.eventB/(f32)(RECORD_PRECISION),
         (f32)record.eventSum/(f32)(RECORD_PRECISION));
};

#define RECORDS_PER_PAGE (8)
#define PAGE_SIZE ((RECORDS_PER_PAGE) * sizeof(Record))

typedef struct Page {
  Record records[RECORDS_PER_PAGE];
  i32 record_count;
}Page;

bool32 page_append_record(Page* page, Record record) {
  if (page->record_count >= RECORDS_PER_PAGE) {
    return FALSE;
  }
  page->records[page->record_count] = record;
  page->record_count += 1;
  return TRUE;
}

global i32 GdiskReads = 0;
global i32 GdiskWrites = 0;

typedef struct Tape {
  TapeKind tapeKind;
  Page cachedPage;
  i32 cachedPageIndex;
  Page bufferPage;
  usize pageCount;
  FILE* stream;
} Tape;

global Tape Gtape = {
  .tapeKind = TAPE_INVALID
};

inline usize tape_page_count_from_size(usize fileSize)
{
  usize recordCount = (fileSize / sizeof(Record));
  usize pageCount = (recordCount + (RECORDS_PER_PAGE-1)) / RECORDS_PER_PAGE;
  return pageCount;
}

void tape_cache_page(FILE* stream, Page* inputPage, i32 pageIndex)
{
  // NOTE: the stream must be valid
  // NOTE: pageIndex must be valid
  // NOTE: this is not a user function it does no data validation
  // it exists only to calculate partial page's length correctly
  fseek(stream, 0, SEEK_SET);
  fread((void*)inputPage, sizeof(Page), 1, stream);
  for (i32 i = 0;i < RECORDS_PER_PAGE;++i)
  {
    Record curr = inputPage->records[i];
    if (curr.eventA == 0xffffffff
        && curr.eventB == 0xffffffff
        && curr.eventSum == 0xffffffff)
    {
      break;
    }
    inputPage->record_count += 1;
  }
}

Tape tape_load(TapeKind kind) {
  Tape result = {0};
  result.stream = file_open(tape_str[kind]);
  result.tapeKind = kind;
  usize fileSize = file_get_size(result.stream);
  if (fileSize == 0)
  {
    // file size is zero, therefore it's a new file, therefore
    // not much to do here
    memset(result.bufferPage.records, 0xff, RECORDS_PER_PAGE * sizeof(Record));
    return result;
  }
  result.pageCount = tape_page_count_from_size(fileSize);
  // cache in the first page cause why not
  tape_cache_page(result.stream, &result.cachedPage, 0);

  // TODO: load in write buffer
  tape_cache_page(result.stream, &result.bufferPage, result.pageCount-1);
  return result;
}
void tape_buffer_page_commit(Tape* tape)
{
  fwrite(tape->bufferPage.records, sizeof(Record), RECORDS_PER_PAGE, tape->stream);
  tape->bufferPage.record_count = 0;
  memset(tape->bufferPage.records, 0xff, RECORDS_PER_PAGE * sizeof(Record));
}

void tape_unload(Tape* tape) 
{
  if (tape->stream == NULL)
  {
    return;
  }
  if (tape->bufferPage.record_count > 0)
  {
    tape_buffer_page_commit(tape);
  }
  fclose(tape->stream);
  memset(tape, 0, sizeof(Tape));
}

inline bool32 page_contains_record(Tape* tape, i32 recordIndex) {
  i32 pageStartingAbsIndex = RECORDS_PER_PAGE * tape->cachedPageIndex;
  return (recordIndex >= pageStartingAbsIndex) && (recordIndex <= pageStartingAbsIndex + RECORDS_PER_PAGE);
}

bool32 tape_append_record(TapeKind kind, Record record) 
{
  bool32 result = TRUE;
  assert(kind < __TAPE_COUNT && "cannot access an invalid state!\n");
  if (kind != Gtape.tapeKind) 
  {
    tape_unload(&Gtape);
    Gtape = tape_load(kind);
  }
  if (!page_append_record(&Gtape.bufferPage, record))
  {
    tape_buffer_page_commit(&Gtape);
    page_append_record(&Gtape.bufferPage, record);
  }
  return result;
}

bool32 db_append_record(Record record) {
  return tape_append_record(MAIN_DATABASE, record);
}


int main(int argc, char** argv) {
  i32 i, j, k;
  Record someRecords[100];
  Record someCleanRecords[100] = {0};
  FILE* db;
  srand((unsigned int)2137);
  for (i = 0;i < 22;++i)
  {
    Record someRecord = record_get_random();
    db_append_record(someRecord);
  }
  tape_unload(&Gtape);
  db = file_open(tape_str[MAIN_DATABASE]);
  usize fileSize = file_get_size(db);
  assert(fileSize % PAGE_SIZE == 0 && "it's not");
  fseek(db, 0, SEEK_SET);
  fread(someRecords, sizeof(Record), 24, db);
  for (i = 0;i < 24;++i)
  {
    printf("%d::", i);
    record_print(someRecords[i]);
  }
  fclose(db);
  return 0;
}
