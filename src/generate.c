#include "polyphase.c"

int main(int argc, char** argv)
{
  unsigned int seed = (unsigned int)time(NULL);
  if (argc < 2)
  {
    printf("Usage: ./generate <count> <name> [opt]seed\n");
    return 1;
  }
  if (argc < 4)
  {
  }
  else
  {
    seed = atoi(argv[3]);
  }
  srand(seed);
  int count = atoi(argv[1]);
  const char* name = argv[2];
  FILE* f = file_open(name); // fopen(name, "wb+");
  for (int i = 0;i < count;++i)
  {
    Record record = record_get_random();
    fwrite((void*)&record, sizeof(Record), 1, f);
  }
  fclose(f);
}
