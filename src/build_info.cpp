#include "build_info.h"

namespace mcg {

const char* version() { return MCG_VERSION; }
int build_number() { return MCG_BUILD_NUMBER; }
const char* program_name() { return "MechCommander Gold Rebuild"; }

}  // namespace mcg
