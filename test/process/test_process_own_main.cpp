#include <cstdio>
#include <iostream>
#include <sstream>
#include <streambuf>

#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_host.hpp"
#include "sueve/sueve_unit.hpp"

TEST(ProcessTest, Skips) { SKIP("no reason"); }

TEST(ProcessTest, WritesThroughStdCout) {
  std::stringbuf captured;
  std::streambuf* const standard_output = std::cout.rdbuf(&captured);
  sueve::default_host().output().write("text");
  std::cout.rdbuf(standard_output);
  EXPECT_EQ(captured.str(), "text");
}

int main(int argc, char** argv) {
  sueve::init(argc, argv);
  std::puts(argv[argc - 1]);
  return sueve::run_all();
}
