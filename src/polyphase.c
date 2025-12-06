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
TAPE_DEF(TAPE_1, "tape1.bin") \
TAPE_DEF(TAPE_2, "tape2.bin") \
TAPE_DEF(TAPE_3, "tape3.bin") \
TAPE_DEF(MAIN_DATABASE, "database.bin") \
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
  i32 joinRandom = (i32)((i32)rand() % RECORD_PRECISION);
  i32 sumRandom = (i32)((i32)rand() % (RECORD_PRECISION - joinRandom));
  result.eventSum = sumRandom;
  i32 aPlusB = sumRandom + joinRandom;
  result.eventA = rand() % aPlusB;
  result.eventB = aPlusB - result.eventA;
  //printf("randomized: a: %d, b: %d, i: %d, s: %d\n", result.eventA, result.eventB, eventJoin, result.eventSum);
  return result;
};

internal inline Record record_get_invalid(void)
{
  return (Record) {.eventA = -1, .eventB = -1, .eventSum = -1 };
}

internal inline i32 record_joint_probability(Record record)
{
  return record.eventA + record.eventB - record.eventSum;
}

internal void record_print(Record record)
{
  printf("A: %.2f, B: %.2f, Sum: %.2f, Joint: %d\n", 
         (f32)record.eventA/(f32)(RECORD_PRECISION),
         (f32)record.eventB/(f32)(RECORD_PRECISION),
         (f32)record.eventSum/(f32)(RECORD_PRECISION),
         record_joint_probability(record)
         );
};

#define RECORDS_PER_PAGE (256)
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

volatile global i32 GdiskReads = 0;
volatile global i32 GdiskWrites = 0;
volatile global bool32 printStuff = 0;

typedef struct Tape {
  Page cachedPage;
  i32 cachedPageIndex;
  Page bufferPage;
  usize pageCount;
  FILE* stream;
  const char* filepath;
} Tape;


u64 GwriteCount = 0;
u64 GreadCount = 0;


internal inline usize tape_page_count_from_size(usize fileSize)
{
  usize recordCount = (fileSize / sizeof(Record));
  usize pageCount = (recordCount + (RECORDS_PER_PAGE-1)) / RECORDS_PER_PAGE;
  return pageCount;
}

internal usize tape_record_count(Tape* tape)
{
  if (tape->pageCount == 0)
  {
    return tape->bufferPage.record_count;
  }
  return (RECORDS_PER_PAGE * (tape->pageCount - 1)) + tape->bufferPage.record_count;
}


internal void tape_cache_page(FILE* stream, Page* inputPage, i32 pageIndex)
{
  // NOTE: the stream must be valid
  // NOTE: this is not a user function it does no data validation
  // it exists only to calculate partial page's length correctly
  fseek(stream, pageIndex*PAGE_SIZE, SEEK_SET);
  fread((void*)inputPage, sizeof(Page), 1, stream);
  GreadCount += 1;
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


internal Tape tape_create_from_cstr(const char* path)
{
  Tape result = {0};
  result.stream = file_open(path);
  usize fileSize = file_get_size(result.stream);
  result.filepath = path;
  if (fileSize == 0)
  {
    // file size is zero, therefore it's a new file, therefore
    // not much to do here
    memset(result.bufferPage.records, 0xff, RECORDS_PER_PAGE * sizeof(Record));
    result.cachedPageIndex = -1;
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
  fseek(tape->stream, 0, SEEK_END);
  fwrite(tape->bufferPage.records, sizeof(Record), RECORDS_PER_PAGE, tape->stream);
  GwriteCount += 1;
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

internal void tape_clean(Tape* tape)
{
  // @Verify
  fclose(tape->stream);
  remove(tape->filepath);
  *tape = tape_create_from_cstr(tape->filepath);
}

internal inline bool32 page_contains_record(Tape* tape, i32 recordIndex)
{
  i32 pageStartingAbsIndex = RECORDS_PER_PAGE * tape->cachedPageIndex;
  return (recordIndex >= pageStartingAbsIndex) && (recordIndex <= pageStartingAbsIndex + RECORDS_PER_PAGE);
}

internal bool32 tape_append_record(Tape* tape, Record record) 
{
  bool32 result = TRUE;
  if (tape->bufferPage.record_count == 0) tape->pageCount += 1;
  if (!page_append_record(&tape->bufferPage, record))
  {
    tape_buffer_page_commit(tape);
    page_append_record(&tape->bufferPage, record);
    tape->pageCount += 1;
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
  i32 requestedPageIndex = tape_page_index_from_record_index(index);
  i32 recordInPageIndex = tape_record_index_in_page(index, requestedPageIndex);
  i32 tapeRecordCount = (i32)tape_record_count(tape);
  // if out of bounds return false
  if (index >= tapeRecordCount)
  {
    return FALSE;
  }
  // if the requestedIndex is in buffer also just read it
  if (requestedPageIndex == (tape->pageCount-1))
  {
    *outputRecord = tape->bufferPage.records[recordInPageIndex];
  }
  // if page is cached just read it
  else if (tape->cachedPageIndex == requestedPageIndex)
  {
    *outputRecord = tape->cachedPage.records[recordInPageIndex];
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

bool32 is_fibonacci(u64 number)
{
  // SLOW:
  if (number == 1) return TRUE;
  u64 a = 1, b = 1, c;
  for (;;)
  {
    c = a + b;
    if (c == number) return TRUE;
    if (c > number) return FALSE;
    a = b;
    b = c;
  }
}
u64 next_fibonacci(u64 a, u64 b)
{
  u64 result = a + b;
  return result;
}

internal void tape_print_records(Tape* tape, i32 startingIndex)
{
  u64 readCount = GreadCount;
  usize recordCount = tape_record_count(tape);
  usize i = (usize)startingIndex;
  printf("record count = %zu\n", recordCount - (usize)startingIndex);
  for (;i < recordCount;++i)
  {
    Record record;
    tape_read_record(tape, (i32)i, &record);
    record_print(record);
  }
  GreadCount = readCount;
}

internal Record tape_read_last_record(Tape* tape)
{
  i32 recordCount = tape->bufferPage.record_count;
  if (recordCount == 0) return record_get_invalid();
  return tape->bufferPage.records[recordCount-1];
}

internal u64 sum_of_runs(u64 workTapesRunCount[3])
{
  return workTapesRunCount[0] + workTapesRunCount[1] + workTapesRunCount[2];
}

bool32 polyphase_merge(Tape* inputTape)
{
  GreadCount = 0;
  GwriteCount = 0;
  // initial distribution
  // dividing the input tape into two other tapes so that
  // they have fibonacci distribution
  // NOTE: two runs may coalece in the initial distribution
  // NOTE: the amount of dummy runs should be stored if it's
  // impossible to ditribute them perfectly
  u64 workTapesRunCount[3] = {0};
  Tape workTapes[3];
  for (int i = 0;i < 3;++i)
  {
    workTapes[i] = tape_create_from_cstr(tape_str[i]);
  }
  usize inputRecordCount = tape_record_count(inputTape);
  Record currRecord = {0}, prevRecord = record_get_invalid();
  u64 currTape = 0;
  u64 nextFibonacci = 1, currFibonacci = 0;
  bool32 increased = FALSE;
  i32 totalRunCount = 0;
  for (usize i = 0;i < inputRecordCount;++i)
  {
    bool32 result = tape_read_record(inputTape, (i32)i, &currRecord);
    assert(result);
    i32 prevRecordValue = record_joint_probability(prevRecord);
    i32 currRecordValue = record_joint_probability(currRecord);
    if (currRecordValue < prevRecordValue) 
    {
      increased = FALSE;
      if (workTapesRunCount[currTape] == nextFibonacci)
      {
        currTape = (currTape == 0 ? 1 : 0);
        u64 temp = nextFibonacci;
        nextFibonacci += currFibonacci;
        currFibonacci = temp;
        Record lastRecord = tape_read_last_record(&workTapes[currTape]);
        // coalesing
        if (currRecordValue > record_joint_probability(lastRecord)) increased = TRUE;
      }
    }
    tape_append_record(&workTapes[currTape], currRecord);
    if (!increased)
    {
      totalRunCount += 1;
      workTapesRunCount[currTape] += 1;
      increased = TRUE;
    }
    prevRecord = currRecord;
  }
  //tape_print_records(&workTapes[0]);
  //printf("---------------------\n");
  //tape_print_records(&workTapes[1]);
  u64 otherTape = currTape == 0 ? 1 : 0;
  assert(workTapesRunCount[otherTape] == currFibonacci);
  u64 dummyRuns= 0;
  if (workTapesRunCount[currTape] != nextFibonacci)
  {
    dummyRuns = nextFibonacci - workTapesRunCount[currTape];
  }
  if (printStuff)
  {
    printf("currTape: %llu\n", currTape);
    printf("t0: %llu(%llu), t1: %llu(%llu)\n", workTapesRunCount[0], currTape == 0 ? dummyRuns : 0 , workTapesRunCount[1], currTape == 1 ? dummyRuns : 0);
  }

  // first phase
  // first phase is only special in that it has to take dummy runs into account
  // maybe i can generalize it somehow?
  i32 iter = 0;
  prevRecord = record_get_invalid();
  u64 targetTape = 2;
  while (dummyRuns != 0)
  {
    tape_read_record(&workTapes[otherTape], iter, &currRecord);
    i32 currRecordValue = record_joint_probability(currRecord);
    i32 prevRecordValue = record_joint_probability(prevRecord);
    if (currRecordValue < prevRecordValue)
    {
      dummyRuns -= 1;
      workTapesRunCount[otherTape] -= 1;
      workTapesRunCount[targetTape] += 1;
    }
    // this is the same as the loop condition but i need to stop here because
    // i don't want to append if dummy runs have been exshausted
    // ugly as hell tho
    if (dummyRuns == 0) break;
    tape_append_record(&workTapes[2], currRecord);
    prevRecord = currRecord;
    iter += 1;
  }
  // TODO: redo this print call
  if (printStuff)
  {
    printf("t0: %llu(%llu), t1: %llu(%llu), t2: %llu\n", workTapesRunCount[0], currTape == 0 ? dummyRuns : 0 , workTapesRunCount[1], currTape == 1 ? dummyRuns : 0, workTapesRunCount[targetTape]);
  }

  u64 temp = currTape;
  currTape = otherTape;
  otherTape = temp;
  // all other phases
  i32 iters[3] = {0};
  iters[currTape] = iter;
  u64 sum = sum_of_runs(workTapesRunCount);
  i32 phases = 0;
  while (sum != 1)
  {
    if (printStuff)
    {
      printf("-----------------------phase nr: %d\n", phases);
      printf("-----------------------BEFORE MERGE\n");
      printf("current tape: \n");
      printf("run count: %llu\n", workTapesRunCount[currTape]);
      tape_print_records(&workTapes[currTape], iters[currTape]);
      printf("other tape: \n");
      printf("run count: %llu\n", workTapesRunCount[otherTape]);
      tape_print_records(&workTapes[otherTape], iters[otherTape]);
      printf("target tape: \n");
      printf("run count: %llu\n", workTapesRunCount[targetTape]);
      tape_print_records(&workTapes[targetTape], iters[targetTape]);
    }
    // single iteration
    while (workTapesRunCount[currTape] != 0)
    {
      Record prevCurrRecord = record_get_invalid();
      Record prevOtherRecord = record_get_invalid();
      i32 localCurrIter = 0, localOtherIter = 0;
      for (;;)
      {
        Record currTapeRecord, otherTapeRecord;
        bool32 currResult = tape_read_record(&workTapes[currTape], iters[currTape] + localCurrIter, &currTapeRecord);
        bool32 otherResult = tape_read_record(&workTapes[otherTape], iters[otherTape] + localOtherIter, &otherTapeRecord);
        i32 currRecordValue = record_joint_probability(currTapeRecord);
        i32 otherRecordValue = record_joint_probability(otherTapeRecord);
        i32 prevCurrRecordValue = record_joint_probability(prevCurrRecord);
        i32 prevOtherRecordValue = record_joint_probability(prevOtherRecord);
        bool32 currRunIsOver = (currRecordValue < prevCurrRecordValue) || !currResult;
        bool32 otherRunIsOver = (otherRecordValue < prevOtherRecordValue) || !otherResult;
        if (currRunIsOver && otherRunIsOver) break;
        if (currRunIsOver)
        {
          tape_append_record(&workTapes[targetTape], otherTapeRecord);
          prevOtherRecord = otherTapeRecord;
          localOtherIter += 1;
        }
        else if (otherRunIsOver)
        {
          tape_append_record(&workTapes[targetTape], currTapeRecord);
          prevCurrRecord = currTapeRecord;
          localCurrIter += 1;
        }
        else if ((currRecordValue < otherRecordValue))
        {
          tape_append_record(&workTapes[targetTape], currTapeRecord);
          prevCurrRecord = currTapeRecord;
          localCurrIter += 1;
        }
        else if ((currRecordValue >= otherRecordValue))
        {
          tape_append_record(&workTapes[targetTape], otherTapeRecord);
          prevOtherRecord = otherTapeRecord;
          localOtherIter += 1;
        }
      }
      iters[currTape] += localCurrIter;
      iters[otherTape] += localOtherIter;
      workTapesRunCount[currTape] -= 1;
      workTapesRunCount[otherTape] -= 1;
      workTapesRunCount[targetTape] += 1;
    }
    tape_clean(&workTapes[currTape]);
    iters[currTape] = 0;
    if (printStuff)
    {
      printf("-----------------------AFTER MERGE\n");
      printf("curr tape:\nrecord count = 0\n");
      printf("other tape: \n");
      printf("run count: %llu\n", workTapesRunCount[otherTape]);
      tape_print_records(&workTapes[otherTape], iters[otherTape]);
      printf("target tape: \n");
      printf("run count: %llu\n", workTapesRunCount[targetTape]);
      tape_print_records(&workTapes[targetTape], iters[targetTape]);
    }
    // current tape is zeroed and is now our target tape
    // what was other tape is the tape with less runs therefore it's the current tape
    // and target tape has the most runs and is the other tape
    temp = targetTape;
    targetTape = currTape;
    currTape = otherTape;
    otherTape = temp;
    sum = sum_of_runs(workTapesRunCount);
    phases += 1;
  }
  if (printStuff)
  {
    printf("----\n");
    tape_print_records(&workTapes[otherTape], 0);
    //printf("initial total run count = %d\n", totalRunCount);
    //printf("read count = %llu\n", GreadCount);
    //printf("write count = %llu\n", GwriteCount);
    //printf("phases count = %d\n", phases+1);
  }
    printf("initial total run count = %d\n", totalRunCount);
    printf("read count = %llu\n", GreadCount);
    printf("write count = %llu\n", GwriteCount);
    printf("phases count = %d\n", phases+1);
  const char* resultFile = workTapes[otherTape].filepath;
  const char* file1 = workTapes[currTape].filepath;
  const char* file2 = workTapes[targetTape].filepath;
  for (int i = 0;i < 3;++i)
  {
    tape_unload(&workTapes[i]);
  }
  rename(resultFile, "result.bin");
  remove(file1);
  remove(file2);
  return TRUE;
}

#if 0
internal bool32 tape_read_next(Tape* tape, Record* outputRecord)
{
  bool32 result = TRUE;
  assert(tape->tapeKind < __TAPE_COUNT && "cannot access an invalid state!\n");
  return TRUE;
}
#endif

int main2()
{
  for (int i = 0;i < 100;++i)
  {
    Record record = record_get_random();
    record_print(record);
  }
  return 0;
}

int notmain(int argc, char** argv)
{
  i32 i, j, k;
  Record someRecords[100];
  Record someCleanRecords[100] = {0};
  FILE* db;
  srand((unsigned int)2138);
  Tape mainTape = tape_create_from_cstr("database.bin");
  for (i = 0;i < 10001;++i)
  {
    Record record = record_get_random();
    tape_append_record(&mainTape, record);
  }
  tape_print_records(&mainTape, 0);
  polyphase_merge(&mainTape);
  tape_unload(&mainTape);
  printf("OKI\n");
  return 0;
}
