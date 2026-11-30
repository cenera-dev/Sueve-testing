#ifndef SUEVE_PROPERTY_CHOICES_HPP
#define SUEVE_PROPERTY_CHOICES_HPP

#include <cstdint>
#include <random>
#include <vector>

namespace sueve::detail {

using Choices = std::vector<std::uint64_t>;

// The choices of one property case. Each draw records one choice, also when
// only one choice is possible. A smaller choice gives a simpler value.
//
// A replay uses the given choices in their order. A choice that is too large
// for its draw becomes the largest one that the draw permits. After the last
// choice, each draw gets 0. The recorded choices are those that the draws got.
class ChoiceStream {
 public:
  // The engine must outlive the stream.
  explicit ChoiceStream(std::mt19937_64& engine);
  explicit ChoiceStream(Choices replayed);
  ChoiceStream(const ChoiceStream&) = delete;
  ChoiceStream& operator=(const ChoiceStream&) = delete;

  // A number from 0 to `largest`, each with the same probability.
  std::uint64_t choose(std::uint64_t largest);
  const Choices& recorded() const;

 private:
  std::uint64_t next_choice(std::uint64_t largest);
  std::uint64_t replayed_choice(std::uint64_t largest) const;

  std::mt19937_64* _engine = nullptr;
  Choices _replayed;
  Choices _recorded;
};

}  // namespace sueve::detail

#endif  // SUEVE_PROPERTY_CHOICES_HPP
