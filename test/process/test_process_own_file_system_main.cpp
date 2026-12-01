int run_with_own_file_system(const char* call_that_fails,
                             const char* write_that_is_refused);

int main(int argc, char** argv) {
  return run_with_own_file_system(argc > 1 ? argv[1] : "",
                                  argc > 2 ? argv[2] : "");
}
