int run_with_own_file_system(bool checks_second_write);

int main(int argc, char** /*argv*/) {
  return run_with_own_file_system(argc > 1);
}
