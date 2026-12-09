#include <fstream>
#include <limits>
#include <sstream>
#include <string>

#include "expressions/checked_division/CheckedDivision.h"
#include "expressions/checked_division/NEGATED_HALF_UNITS.h"
#include "expressions/checked_division/NEGATED_UNITS.h"
#include "expressions/checked_division/NEGATED_UNITS_LEFT.h"
#include "expressions/checked_division/SelectedByConstant.h"
#include "expressions/checked_division/SelectedBySignedConstant.h"
#include "expressions/checked_division/UNITS_LEFT.h"
#include "expressions/checked_division/UNITS_PER_ITEM.h"
#include "expressions/checked_division/WideOperands.h"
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

TEST(CheckedDivisionConstantTest, minusOneConstants)
{
    static_assert(NEGATED_UNITS == -100, "NEGATED_UNITS must be a constant expression!");
    static_assert(NEGATED_UNITS_LEFT == 0, "NEGATED_UNITS_LEFT must be a constant expression!");
    static_assert(NEGATED_HALF_UNITS == -50, "NEGATED_HALF_UNITS must be a constant expression!");
}

TEST(CheckedDivisionConstantTest, choiceWithMinusOneCases)
{
    {
        SelectedBySignedConstant data;
        data.emplace<SelectedBySignedConstant::Tag::negated>(0x12);
        auto bitBuffer = zserio::serialize(data, NEGATED_UNITS);
        SelectedBySignedConstant readData;
        const zserio::View readView = zserio::deserialize(bitBuffer, readData, NEGATED_UNITS);
        ASSERT_EQ(SelectedBySignedConstant::Tag::negated, readView.zserioChoiceTag());
        ASSERT_EQ(data, readData);
    }
    {
        SelectedBySignedConstant data;
        data.emplace<SelectedBySignedConstant::Tag::negatedNext>(0x1234);
        auto bitBuffer = zserio::serialize(data, zserio::Int32(-101));
        SelectedBySignedConstant readData;
        const zserio::View readView = zserio::deserialize(bitBuffer, readData, zserio::Int32(-101));
        ASSERT_EQ(SelectedBySignedConstant::Tag::negatedNext, readView.zserioChoiceTag());
        ASSERT_EQ(data, readData);
    }
    {
        SelectedBySignedConstant data;
        data.emplace<SelectedBySignedConstant::Tag::negatedHalf>(0x12345678);
        auto bitBuffer = zserio::serialize(data, NEGATED_HALF_UNITS);
        SelectedBySignedConstant readData;
        const zserio::View readView = zserio::deserialize(bitBuffer, readData, NEGATED_HALF_UNITS);
        ASSERT_EQ(SelectedBySignedConstant::Tag::negatedHalf, readView.zserioChoiceTag());
        ASSERT_EQ(data, readData);
    }
    {
        SelectedBySignedConstant data;
        data.emplace<SelectedBySignedConstant::Tag::other>(UINT64_C(0x123456789));
        auto bitBuffer = zserio::serialize(data, zserio::Int32(100));
        SelectedBySignedConstant readData;
        const zserio::View readView = zserio::deserialize(bitBuffer, readData, zserio::Int32(100));
        ASSERT_EQ(SelectedBySignedConstant::Tag::other, readView.zserioChoiceTag());
        ASSERT_EQ(data, readData);
    }
}

TEST(CheckedDivisionWideTest, wideOperands)
{
    WideOperands data;
    data.dividendVarint = INT64_C(-4611686018427394048); // -(2^62 + 3 * 2^11)
    data.divisorVarint = 2048;
    data.dividendVaruint = UINT64_C(18446744073709549568); // 2^64 - 2^11
    data.divisorVaruint = 2048;
    data.dividendInt32Bits = std::numeric_limits<int32_t>::min();
    data.divisorInt32Bits = 2;
    data.dividendUInt32Bits = std::numeric_limits<uint32_t>::max();
    data.divisorUInt32Bits = 65536;
    data.dividendInt64Bits = std::numeric_limits<int64_t>::min();
    data.divisorInt64Bits = 2;
    data.dividendUInt64Bits = UINT64_C(18446744073709547520); // 2^64 - 2^12
    data.divisorUInt64Bits = UINT64_C(4294967296); // 2^32

    const zserio::View view(data);
    ASSERT_EQ(INT64_C(-2251799813685251), view.divideVarint());
    ASSERT_EQ(0, view.moduloVarint());
    ASSERT_EQ(UINT64_C(9007199254740991), view.divideVaruint());
    ASSERT_EQ(0, view.moduloVaruint());
    ASSERT_EQ(-1073741824, view.divideInt32Bits());
    ASSERT_EQ(0, view.moduloInt32Bits());
    ASSERT_EQ(65535, view.divideUInt32Bits());
    ASSERT_EQ(65535, view.moduloUInt32Bits());
    ASSERT_EQ(INT64_C(-4611686018427387904), view.divideInt64Bits());
    ASSERT_EQ(0, view.moduloInt64Bits());
    ASSERT_EQ(UINT64_C(4294967295), view.divideUInt64Bits());
    ASSERT_EQ(UINT64_C(4294963200), view.moduloUInt64Bits());

    auto bitBuffer = zserio::serialize(data);
    WideOperands readData;
    zserio::deserialize(bitBuffer, readData);
    ASSERT_EQ(data, readData);
}

// The values above are the same with the plain and with the checked operators, so these tests read the
// generated sources to see that a divisor read from the data goes through the checked call. The test runs in
// the build directory, where the generated sources of this suite are.
class CheckedDivisionGeneratedCodeTest : public ::testing::Test
{
protected:
    static std::string readGeneratedFile(const std::string& fileName)
    {
        std::ifstream file(GENERATED_DIRECTORY + fileName, std::ios::binary);
        EXPECT_TRUE(file.is_open()) << GENERATED_DIRECTORY << fileName;
        std::stringstream stream;
        stream << file.rdbuf();
        std::string text = stream.str();
        // the generated text has the line endings of the templates, which a checkout on Windows can change
        std::string::size_type position = 0;
        while ((position = text.find('\r', position)) != std::string::npos)
        {
            text.erase(position, 1);
        }

        return text;
    }

    static std::string functionBody(const std::string& text, const std::string& signature)
    {
        const std::string::size_type start = text.find(signature);
        if (start == std::string::npos)
        {
            return std::string();
        }

        const std::string::size_type end = text.find("\n}", start);

        return text.substr(start, end - start);
    }

    static constexpr const char* GENERATED_DIRECTORY = "language/expressions/gen/expressions/checked_division/";
};

TEST_F(CheckedDivisionGeneratedCodeTest, functionsCallCheckedDivision)
{
    const std::string text = readGeneratedFile("CheckedDivision.cpp");
    const std::string prefix = "View<::expressions::checked_division::CheckedDivision>::";
    ASSERT_NE(std::string::npos,
            functionBody(text, prefix + "divide32() const")
                    .find("::zserio::detail::checkedDivide(dividend32(), divisor32())"));
    ASSERT_NE(std::string::npos,
            functionBody(text, prefix + "modulo32() const")
                    .find("::zserio::detail::checkedModulo(dividend32(), divisor32())"));
    ASSERT_NE(std::string::npos,
            functionBody(text, prefix + "divide64() const")
                    .find("::zserio::detail::checkedDivide(dividend64(), divisor64())"));
    ASSERT_NE(std::string::npos,
            functionBody(text, prefix + "modulo64() const")
                    .find("::zserio::detail::checkedModulo(dividend64(), divisor64())"));
    ASSERT_NE(std::string::npos,
            functionBody(text, prefix + "divideU64() const")
                    .find("::zserio::detail::checkedDivide(dividendU64(), divisor())"));
    ASSERT_NE(std::string::npos,
            functionBody(text, prefix + "moduloU64() const")
                    .find("::zserio::detail::checkedModulo(dividendU64(), divisor())"));
}

TEST_F(CheckedDivisionGeneratedCodeTest, readCallsCheckedDivision)
{
    const std::string text = readGeneratedFile("CheckedDivision.cpp");
    const std::string read = functionBody(text,
            "View<::expressions::checked_division::CheckedDivision> "
            "ObjectTraits<::expressions::checked_division::CheckedDivision>::read(");
    ASSERT_NE(std::string::npos,
            read.find("detail::read<ArrayType::NORMAL>(reader, data.items, "
                      "static_cast<size_t>(::zserio::detail::checkedDivide(view.total(), view.divisor())))"));
    ASSERT_NE(std::string::npos,
            read.find("if (::zserio::detail::checkedModulo(view.total(), view.divisor()) != 0)"));
    ASSERT_NE(std::string::npos,
            read.find("view.bounded() <= ::zserio::detail::checkedDivide(view.total(), view.divisor())"));
    ASSERT_NE(std::string::npos,
            read.find(
                    "static_cast<uint8_t>(::zserio::detail::checkedModulo(view.total(), view.divisor()) + 1)"));
}

TEST_F(CheckedDivisionGeneratedCodeTest, wideOperandsCallCheckedDivision)
{
    const std::string text = readGeneratedFile("WideOperands.cpp");
    const std::string prefix = "View<::expressions::checked_division::WideOperands>::";
    ASSERT_NE(std::string::npos,
            functionBody(text, prefix + "divideVarint() const")
                    .find("::zserio::detail::checkedDivide(dividendVarint(), divisorVarint())"));
    ASSERT_NE(std::string::npos,
            functionBody(text, prefix + "moduloUInt64Bits() const")
                    .find("::zserio::detail::checkedModulo(dividendUInt64Bits(), divisorUInt64Bits())"));
}

TEST_F(CheckedDivisionGeneratedCodeTest, constantsKeepPlainOperator)
{
    const std::string unitsPerItem = readGeneratedFile("UNITS_PER_ITEM.h");
    ASSERT_NE(std::string::npos, unitsPerItem.find("::expressions::checked_division::NUM_UNITS / ("));
    ASSERT_EQ(std::string::npos, unitsPerItem.find("checkedDivide"));

    const std::string negatedUnits = readGeneratedFile("NEGATED_UNITS.h");
    ASSERT_NE(std::string::npos,
            negatedUnits.find(
                    "::expressions::checked_division::NUM_UNITS / ::expressions::checked_division::MINUS_ONE"));
    ASSERT_EQ(std::string::npos, negatedUnits.find("checkedDivide"));
}

} // namespace checked_division
} // namespace expressions
