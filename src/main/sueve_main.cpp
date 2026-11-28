#include "sueve/sueve_core_entry.hpp"

int main(int argc, char** argv) {
  sueve::init(argc, argv, sueve::ExtraArgs::REJECT);
  return sueve::run_all();
}
