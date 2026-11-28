#include "sueve/sueve_host.hpp"
#include "sueve/sueve_host_std.hpp"

namespace sueve {

Host& default_host() {
  static StdHost host;
  return host;
}

}  // namespace sueve
