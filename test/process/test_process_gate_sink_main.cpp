void run_with_a_failing_sink(bool writes_results);

int main(int argc, char** /*argv*/) { run_with_a_failing_sink(argc > 1); }
