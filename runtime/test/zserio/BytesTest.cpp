#include "gtest/gtest.h"
#include "zserio/Bytes.h"

namespace zserio
{

TEST(BytesTest, bitSizeOf)
{
    EXPECT_EQ((1 + 2) * 8, detail::bitSizeOf(Bytes({0xAB, 0xC0})));
    EXPECT_EQ(8, detail::bitSizeOf(Bytes({})));

    const size_t testBytesLength = static_cast<size_t>(1U << 7U);
    const Bytes testBytes(testBytesLength, 0xAB);
    EXPECT_EQ((2 + testBytesLength) * 8, detail::bitSizeOf(testBytes));
    EXPECT_EQ((2 + testBytesLength) * 8, detail::initializeOffsets(testBytes, 3));
}

} // namespace zserio
