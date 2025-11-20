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

internal usize file_get_size(FILE* file)
{
  long result = 0;
  fseek(file, 0, SEEK_END);
  result = ftell(file);
  rewind(file);
  return result;
}

internal FILE* file_open(const char* path)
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


internal Record record_get_random(void)
{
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

internal inline Record record_get_invalid(void)
{
  return (Record) {.eventA = -1, .eventB = -1, .eventSum = -1 };
}

internal inline void record_print(Record record)
{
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

internal bool32 page_append_record(Page* page, Record record)
{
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

Tape Gtapes[__TAPE_COUNT];


internal inline usize tape_page_count_from_size(usize fileSize)
{
  usize recordCount = (fileSize / sizeof(Record));
  usize pageCount = (recordCount + (RECORDS_PER_PAGE-1)) / RECORDS_PER_PAGE;
  return pageCount;
}

internal usize tape_record_count(Tape* tape)
{
  if (tape->pageCount == 0) return 0;
  return (RECORDS_PER_PAGE * (tape->pageCount - 1)) + tape->bufferPage.record_count;
}


internal void tape_cache_page(FILE* stream, Page* inputPage, i32 pageIndex)
{
  // NOTE: the stream must be valid
  // NOTE: this is not a user function it does no data validation
  // it exists only to calculate partial page's length correctly
  fseek(stream, pageIndex*PAGE_SIZE, SEEK_SET);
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

internal Tape tape_load(TapeKind kind)
{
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
  tape_cache_page(result.stream, &result.bufferPage, (i32)result.pageCount-1);
  return result;
}

internal void tape_buffer_page_commit(Tape* tape)
{
  fwrite(tape->bufferPage.records, sizeof(Record), RECORDS_PER_PAGE, tape->stream);
  tape->bufferPage.record_count = 0;
  memset(tape->bufferPage.records, 0xff, RECORDS_PER_PAGE * sizeof(Record));
}

internal void tape_unload(Tape* tape) 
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

internal inline bool32 page_contains_record(Tape* tape, i32 recordIndex)
{
  i32 pageStartingAbsIndex = RECORDS_PER_PAGE * tape->cachedPageIndex;
  return (recordIndex >= pageStartingAbsIndex) && (recordIndex <= pageStartingAbsIndex + RECORDS_PER_PAGE);
}

internal bool32 tape_append_record(Tape* tape, Record record) 
{
  bool32 result = TRUE;
  assert(tape->tapeKind < __TAPE_COUNT && "cannot access an invalid state!\n");
  if (!page_append_record(&tape->bufferPage, record))
  {
    tape_buffer_page_commit(tape);
    page_append_record(&tape->bufferPage, record);
  }
  return result;
}


internal inline i32 tape_page_index_from_record_index(i32 recordIndex)
{
  return recordIndex / RECORDS_PER_PAGE;
}

internal inline i32 tape_record_index_in_page(i32 recordIndex, i32 pageIndex)
{
  return recordIndex - (pageIndex * RECORDS_PER_PAGE);
}

internal bool32 tape_read_record(Tape* tape, i32 index, Record* outputRecord)
{
  bool32 result = TRUE;
  assert(tape->tapeKind < __TAPE_COUNT && "cannot access an invalid state!\n");
  i32 requestedPageIndex = tape_page_index_from_record_index(index);
  i32 recordInPageIndex = tape_record_index_in_page(index, requestedPageIndex);
  i32 tapeRecordCount = (i32)tape_record_count(tape);
  assert(index < tapeRecordCount && "an out of bounds read"); // for testing
  // if out of bounds return false
  if (index >= tapeRecordCount)
  {
    return FALSE;
  }
  // if page is cached just read it
  else if (tape->cachedPageIndex == requestedPageIndex)
  {
    *outputRecord = tape->cachedPage.records[recordInPageIndex];
  }
  // if the requestedIndex is in buffer also just read it
  else if (requestedPageIndex == (tape->pageCount + 1))
  {
    *outputRecord = tape->bufferPage.records[recordInPageIndex];
  }
  // if the page is not cached cache it an read
  else
  {
    tape_cache_page(tape->stream, &tape->cachedPage, requestedPageIndex);
    tape->cachedPageIndex = requestedPageIndex;
    *outputRecord = tape->cachedPage.records[recordInPageIndex];
  }
  return result;
}


#if 0
internal bool32 tape_read_next(Tape* tape, Record* outputRecord)
{
  bool32 result = TRUE;
  assert(tape->tapeKind < __TAPE_COUNT && "cannot access an invalid state!\n");
  return TRUE;
}
#endif

int main(int argc, char** argv)
{
  i32 i, j, k;
  Record someRecords[100];
  Record someCleanRecords[100] = {0};
  FILE* db;
  srand((unsigned int)2137);
  Gtapes[MAIN_DATABASE] = tape_load(MAIN_DATABASE);
  #define RANDOM_RECORDS 22
  for (i = 0;i < RANDOM_RECORDS;++i)
  {
    Record someRecord = record_get_random();
    tape_append_record(&Gtapes[MAIN_DATABASE], someRecord);
    someRecords[i] = someRecord;
  }
  tape_unload(&Gtapes[MAIN_DATABASE]);
  Gtapes[MAIN_DATABASE] = tape_load(MAIN_DATABASE);
  usize recordCount = tape_record_count(&Gtapes[MAIN_DATABASE]);
  assert(recordCount == RANDOM_RECORDS && "we got some weird record count bug");
  for (i = 0;i < recordCount;++i)
  {
    Record record = {0};
    bool32 result = tape_read_record(&Gtapes[MAIN_DATABASE], i, &record);
    assert(result != FALSE);
    assert(record.eventA == someRecords[i].eventA);
    assert(record.eventB == someRecords[i].eventB);
    assert(record.eventSum == someRecords[i].eventSum);
  }
  printf("OKI\n");
  return 0;
}
