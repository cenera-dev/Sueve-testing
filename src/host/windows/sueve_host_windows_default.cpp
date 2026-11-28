#include "sueve/sueve_host.hpp"
#include "sueve/sueve_host_windows.hpp"

namespace sueve {

Host& default_host() {
  static WindowsHost host;
  return host;
}

}  // namespace sueve
