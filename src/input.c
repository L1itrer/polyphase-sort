#include "polyphase.c"


int main(int argc, char** argv)
{
  int count = 0;
  char name[1024] = {0};
  printf("<name> <count>: ");
  scanf("%s %d", name, &count);
  FILE* f = file_open(name);
  printf("\n");
  for (int i = 0;i < count;++i)
  {
    i32 x, y, z;
    printf("x, y, z:");
    scanf("%d %d %d\n", &x, &y, &z);
    printf("\n");
    Record record;
    record.eventA = x;
    record.eventB = y;
    record.eventSum = z;
    fwrite((void*)&record, sizeof(Record), 1, f);
  }
  fclose(f);
  return 0;
}
