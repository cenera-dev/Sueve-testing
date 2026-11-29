#include <locale>
#include <sstream>

#include "sueve/sueve_unit.hpp"

namespace {

class GermanLocale {
 public:
  GermanLocale()
      : _previous(std::locale::global(std::locale(
            std::locale("de-DE"), std::locale::classic(), std::locale::time))) {
  }
  GermanLocale(const GermanLocale&) = delete;
  GermanLocale& operator=(const GermanLocale&) = delete;
  ~GermanLocale() { std::locale::global(_previous); }

 private:
  std::locale _previous;
};

TEST(UnitCompareNamedLocale, ALocaleWithSomeClassicFacetsHasClassicNumbers) {
  const GermanLocale german_locale;
  std::ostringstream os;
  os << 12345;
  EXPECT_EQ(os.str(), "12.345");
  EXPECT_EQ(sueve::detail::printed_value(12345), "12345");
}

}  // namespace
