#include "gtest/gtest.h"
#include "templates/templated_struct_recursion/TemplatedStructRecursion.h"
#include "test_utils/TestUtility.h"
#include "zserio/CppRuntimeException.h"
#include "zserio/RebindAlloc.h"
#include "zserio/SerializeUtil.h"

namespace templates
{
namespace templated_struct_recursion
{

using AllocatorType = TemplatedStructRecursion::allocator_type;
template <typename T>
using VectorType = zserio::Vector<T, zserio::RebindAlloc<AllocatorType, T>>;

TEST(TemplatedStructRecursionTest, writeRead)
{
    TemplatedStructRecursion data;
    data.recursiveTemplate.data = VectorType<zserio::UInt32>{{1, 2, 3}};
    data.recursiveTemplate.recursiveTemplate = RecursiveTemplate<zserio::UInt32>{
            VectorType<zserio::UInt32>{2, 3, 4},
            // lengthof(data) == 0 -> end of recursion
            RecursiveTemplate<zserio::UInt32>{VectorType<zserio::UInt32>{}, std::nullopt}};

    test_utils::writeReadTest(data);
}

namespace
{

// a chain of instances of the template, each one holding the next one while its data is not empty
TemplatedStructRecursion createChain(size_t numNested)
{
    RecursiveTemplate<zserio::UInt32> recursiveTemplate{VectorType<zserio::UInt32>{}, std::nullopt};
    for (size_t i = 0; i < numNested; ++i)
    {
        RecursiveTemplate<zserio::UInt32> parent{
                VectorType<zserio::UInt32>{static_cast<uint32_t>(i)}, std::move(recursiveTemplate)};
        recursiveTemplate = std::move(parent);
    }

    TemplatedStructRecursion data;
    data.recursiveTemplate = std::move(recursiveTemplate);
    return data;
}

} // namespace

TEST(TemplatedStructRecursionTest, readMaxDepth)
{
    // each nested instance of the template is one level
    const size_t numNested = 10;
    const TemplatedStructRecursion data = createChain(numNested);
    const auto bitBuffer = zserio::serialize(data);

    zserio::ReadLimits readLimits;
    readLimits.setMaxDepth(numNested);
    TemplatedStructRecursion readData;
    zserio::deserialize(bitBuffer, readLimits, readData);
    ASSERT_EQ(data, readData);

    readLimits.setMaxDepth(numNested - 1);
    try
    {
        zserio::deserialize(bitBuffer, readLimits, readData);
        FAIL() << "Expected CppRuntimeException!";
    }
    catch (const zserio::CppRuntimeException& exception)
    {
        ASSERT_STREQ("BitStreamReader: Depth limit exceeded while reading a recursive type!", exception.what());
    }
}

} // namespace templated_struct_recursion
} // namespace templates
