#include "test_core_comma_locale.hpp"

#include <locale>
#include <string>

namespace sueve_test {

namespace {

class CommaNumbers : public std::numpunct<char> {
 protected:
  char do_decimal_point() const override { return ','; }
  char do_thousands_sep() const override { return '.'; }
  std::string do_grouping() const override { return "\3"; }
};

}  // namespace

std::locale comma_numbers_locale() {
  return {std::locale::classic(), new CommaNumbers};
}

}  // namespace sueve_test
