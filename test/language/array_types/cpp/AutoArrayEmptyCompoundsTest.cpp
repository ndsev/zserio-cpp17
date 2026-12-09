#include "array_types/auto_array_empty_compounds/AutoArray.h"
#include "gtest/gtest.h"
#include "zserio/CppRuntimeException.h"
#include "zserio/ReadLimits.h"
#include "zserio/RebindAlloc.h"
#include "zserio/SerializeUtil.h"

namespace array_types
{
namespace auto_array_empty_compounds
{

using AllocatorType = AutoArray::allocator_type;
template <typename T>
using VectorType = zserio::Vector<T, zserio::RebindAlloc<AllocatorType, T>>;

class AutoArrayEmptyCompoundsTest : public ::testing::Test
{
protected:
    static AutoArray createData(size_t numElements)
    {
        return AutoArray(VectorType<EmptyStruct>(numElements), VectorType<DisabledFieldsStruct>(numElements),
                VectorType<EmptyCaseChoice>(numElements));
    }

    static uint64_t calcNeededMemory(size_t numElements)
    {
        return numElements * (sizeof(EmptyStruct) + sizeof(DisabledFieldsStruct) + sizeof(EmptyCaseChoice));
    }

    static constexpr size_t NUM_ELEMENTS = 5;
};

TEST_F(AutoArrayEmptyCompoundsTest, bitSizeOf)
{
    // only the three array lengths occupy bits
    const AutoArray data = createData(NUM_ELEMENTS);
    const zserio::View view(data);
    ASSERT_EQ(3 * 8, zserio::detail::bitSizeOf(view));
}

TEST_F(AutoArrayEmptyCompoundsTest, readWithMemoryLimit)
{
    const AutoArray data = createData(NUM_ELEMENTS);
    const auto bitBuffer = zserio::serialize(data);
    const uint64_t neededMemory = calcNeededMemory(NUM_ELEMENTS);

    // limit which is exactly enough
    {
        zserio::ReadLimits readLimits;
        readLimits.setMemoryLimit(neededMemory);
        zserio::BitStreamReader reader(bitBuffer, zserio::ArrayPreallocation(), readLimits);
        AutoArray readData;
        (void)zserio::detail::read(reader, readData);
        ASSERT_EQ(data, readData);
        ASSERT_EQ(neededMemory, reader.getMemoryUsed());
    }

    // limit which is one byte too small
    {
        zserio::ReadLimits readLimits;
        readLimits.setMemoryLimit(neededMemory - 1);
        zserio::BitStreamReader reader(bitBuffer, zserio::ArrayPreallocation(), readLimits);
        AutoArray readData;
        ASSERT_THROW((void)zserio::detail::read(reader, readData), zserio::CppRuntimeException);
    }
}

TEST_F(AutoArrayEmptyCompoundsTest, deserializeWithMemoryLimit)
{
    const AutoArray data = createData(NUM_ELEMENTS);
    const auto bitBuffer = zserio::serialize(data);
    const uint64_t neededMemory = calcNeededMemory(NUM_ELEMENTS);

    zserio::ReadLimits readLimits;
    readLimits.setMemoryLimit(neededMemory);
    {
        AutoArray readData;
        const zserio::View readView = zserio::deserialize(bitBuffer, readLimits, readData);
        ASSERT_EQ(data, readData);
        ASSERT_EQ(zserio::View(data), readView);
    }

    readLimits.setMemoryLimit(neededMemory - 1);
    {
        AutoArray readData;
        try
        {
            (void)zserio::deserialize(bitBuffer, readLimits, readData);
            FAIL() << "Expected CppRuntimeException!";
        }
        catch (const zserio::CppRuntimeException& exception)
        {
            ASSERT_STREQ("BitStreamReader: Memory limit exceeded while reading an array!", exception.what());
        }
    }
}

} // namespace auto_array_empty_compounds
} // namespace array_types
