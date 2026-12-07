// The test defines the build definition of the default maximum depth as an application would do it in one of
// its own translation units. The default is compiled into the runtime library, so it must not change.
#define ZSERIO_READ_MAX_DEPTH 1

#include "gtest/gtest.h"
#include "zserio/ReadLimits.h"

namespace zserio
{

TEST(ReadLimitsDefinitionsTest, maxDepthDefinitionOutsideRuntimeLibraryDoesNotChangeDefault)
{
    ASSERT_EQ(UINT64_C(256), ReadLimits::DEFAULT_MAX_DEPTH);
    ASSERT_EQ(UINT64_C(256), ReadLimits().getMaxDepth());
}

} // namespace zserio
