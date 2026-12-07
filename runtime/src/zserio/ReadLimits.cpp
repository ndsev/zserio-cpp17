#include "zserio/ReadLimits.h"

// the default maximum depth is compiled into the runtime library, other translation units do not change it
#ifndef ZSERIO_READ_MAX_DEPTH
    #define ZSERIO_READ_MAX_DEPTH 256ULL
#endif

namespace zserio
{

const uint64_t ReadLimits::DEFAULT_MAX_DEPTH = ZSERIO_READ_MAX_DEPTH;

} // namespace zserio
