#include <limits>

#include "expressions/checked_division/CheckedDivision.h"
#include "expressions/checked_division/SelectedByConstant.h"
#include "expressions/checked_division/UNITS_LEFT.h"
#include "expressions/checked_division/UNITS_PER_ITEM.h"
#include "gtest/gtest.h"
#include "zserio/RebindAlloc.h"
#include "zserio/SerializeUtil.h"

namespace expressions
{
namespace checked_division
{

using AllocatorType = CheckedDivision::allocator_type;
template <typename T>
using VectorType = zserio::Vector<T, zserio::RebindAlloc<AllocatorType, T>>;

class CheckedDivisionTest : public ::testing::Test
{
protected:
    static CheckedDivision createData()
    {
        CheckedDivision data;
        data.divisor = DIVISOR;
        data.total = TOTAL;
        data.items = VectorType<zserio::UInt8>{0x01, 0x02};
        data.remainder = 0x07;
        data.bounded = TOTAL / DIVISOR;
        data.quotient.value = TOTAL / DIVISOR;
        data.remainderBits = 5;
        data.dividend32 = 7;
        data.divisor32 = 2;
        data.dividend64 = 9000000000;
        data.divisor64 = 7;
        data.dividendU64 = DIVIDEND_U64;

        return data;
    }

    static constexpr uint8_t DIVISOR = 4;
    static constexpr uint16_t TOTAL = 10;
    static constexpr uint64_t DIVIDEND_U64 = UINT64_C(9223372036854779907); // 2^63 + 4099
};

TEST_F(CheckedDivisionTest, writeRead)
{
    const CheckedDivision data = createData();

    auto bitBuffer = zserio::serialize(data);
    CheckedDivision readData;
    const zserio::View readView = zserio::deserialize(bitBuffer, readData);
    ASSERT_EQ(data, readData);
    ASSERT_EQ(2, readView.items().size());
    ASSERT_TRUE(readView.remainder().has_value());
    ASSERT_EQ(2, readView.quotient().expected());
    ASSERT_EQ(5, readView.remainderBits().value());
    ASSERT_EQ(3, readView.remainderBits().numBits()); // 10 % 4 + 1
}

TEST_F(CheckedDivisionTest, remainderNotUsed)
{
    CheckedDivision data = createData();
    data.total = 8;
    data.remainder.reset();
    data.bounded = 1;
    data.quotient.value = 2;
    data.remainderBits = 1;

    auto bitBuffer = zserio::serialize(data);
    CheckedDivision readData;
    const zserio::View readView = zserio::deserialize(bitBuffer, readData);
    ASSERT_EQ(data, readData);
    ASSERT_FALSE(readView.remainder().has_value());
    ASSERT_EQ(1, readView.remainderBits().numBits());
}

TEST_F(CheckedDivisionTest, functions)
{
    const CheckedDivision data = createData();
    const zserio::View view(data);
    ASSERT_EQ(3, view.divide32());
    ASSERT_EQ(1, view.modulo32());
    ASSERT_EQ(1285714285, view.divide64());
    ASSERT_EQ(5, view.modulo64());
    ASSERT_EQ(UINT64_C(2305843009213694976), view.divideU64()); // 2^61 + 1024
    ASSERT_EQ(3, view.moduloU64());
    ASSERT_DOUBLE_EQ(2.5, view.divideFloat());
}

TEST_F(CheckedDivisionTest, signedDivision)
{
    CheckedDivision data = createData();
    data.dividend32 = -7;
    data.divisor32 = 2;
    data.dividend64 = -9000000000;
    data.divisor64 = 7;
    {
        const zserio::View view(data);
        ASSERT_EQ(-3, view.divide32());
        ASSERT_EQ(-1, view.modulo32());
        ASSERT_EQ(-1285714285, view.divide64());
        ASSERT_EQ(-5, view.modulo64());
    }

    data.dividend32 = std::numeric_limits<int32_t>::min();
    data.divisor32 = 2;
    data.dividend64 = std::numeric_limits<int64_t>::min();
    data.divisor64 = -2;
    {
        const zserio::View view(data);
        ASSERT_EQ(std::numeric_limits<int32_t>::min() / 2, view.divide32());
        ASSERT_EQ(0, view.modulo32());
        ASSERT_EQ(std::numeric_limits<int64_t>::min() / -2, view.divide64());
        ASSERT_EQ(0, view.modulo64());
    }
}

TEST(CheckedDivisionConstantTest, constants)
{
    static_assert(UNITS_PER_ITEM == 50, "UNITS_PER_ITEM must be a constant expression!");
    static_assert(UNITS_LEFT == 1, "UNITS_LEFT must be a constant expression!");
}

TEST(CheckedDivisionConstantTest, choiceWithConstantCases)
{
    {
        SelectedByConstant data;
        data.emplace<SelectedByConstant::Tag::small>(0x12);
        auto bitBuffer = zserio::serialize(data, UNITS_PER_ITEM);
        SelectedByConstant readData;
        const zserio::View readView = zserio::deserialize(bitBuffer, readData, UNITS_PER_ITEM);
        ASSERT_EQ(SelectedByConstant::Tag::small, readView.zserioChoiceTag());
        ASSERT_EQ(data, readData);
    }
    {
        SelectedByConstant data;
        data.emplace<SelectedByConstant::Tag::large>(0x1234);
        auto bitBuffer = zserio::serialize(data, zserio::UInt16(33));
        SelectedByConstant readData;
        const zserio::View readView = zserio::deserialize(bitBuffer, readData, zserio::UInt16(33));
        ASSERT_EQ(SelectedByConstant::Tag::large, readView.zserioChoiceTag());
        ASSERT_EQ(data, readData);
    }
    {
        SelectedByConstant data;
        data.emplace<SelectedByConstant::Tag::other>(0x12345678);
        auto bitBuffer = zserio::serialize(data, zserio::UInt16(1));
        SelectedByConstant readData;
        const zserio::View readView = zserio::deserialize(bitBuffer, readData, zserio::UInt16(1));
        ASSERT_EQ(SelectedByConstant::Tag::other, readView.zserioChoiceTag());
        ASSERT_EQ(data, readData);
    }
}

} // namespace checked_division
} // namespace expressions
