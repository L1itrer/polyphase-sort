#include "polyphase.c"

int main(int argc, char** argv)
{
  if (argc < 2)
  {
    printf("Usage: ./sort <file> <print_diagnostics> \n");
    return 1;
  }
  if (argc == 3)
  {
    printStuff = atoi(argv[2]);
  }
  Tape inputTape = tape_create_from_cstr(argv[1]);
  polyphase_merge(&inputTape);
  tape_unload(&inputTape);
}
