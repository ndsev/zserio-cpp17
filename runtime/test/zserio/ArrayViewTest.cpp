#include <algorithm>

#include "gtest/gtest.h"
#include "zserio/ArrayView.h"
#include "zserio/Types.h"

namespace zserio
{

namespace
{

struct TestObject
{
    UInt32 field;

    constexpr bool operator==(const TestObject& other) const
    {
        return field == other.field;
    }

    constexpr bool operator<(const TestObject& other) const
    {
        return field < other.field;
    }
};

// element which occupies no bits in the stream, like an empty structure
struct EmptyTestObject
{
    constexpr bool operator==(const EmptyTestObject&) const
    {
        return true;
    }
};

// hand-written element which holds a packed array, to test packed arrays nested in an array
struct NestedArrayObject
{
    Vector<UInt16> values;
};

struct VarDynInt16Owner
{
    uint8_t numBits = 10;
};

} // namespace

template <>
class View<EmptyTestObject>
{
public:
    explicit View(const EmptyTestObject&)
    {}
};

template <>
class View<TestObject>
{
public:
    explicit View(const TestObject& data) :
            m_data(data)
    {}

    UInt32 field() const
    {
        return m_data.field;
    }

    constexpr bool operator==(const View& other) const
    {
        return m_data == other.m_data;
    }

    constexpr bool operator!=(const View& other) const
    {
        return !operator==(other);
    }

    constexpr bool operator<(const View& other) const
    {
        return m_data < other.m_data;
    }

private:
    const TestObject& m_data;
};

template <>
class View<NestedArrayObject>
{
public:
    explicit View(const NestedArrayObject& data) :
            m_data(data)
    {}

    ArrayView<const UInt16> values() const
    {
        return ArrayView<const UInt16>(m_data.values);
    }

private:
    const NestedArrayObject& m_data;
};

namespace detail
{

template <>
struct ObjectTraits<TestObject>
{
    struct PackingContext
    {
        DeltaContext field;
    };

    static BitSize bitSizeOf(const View<TestObject>& view, BitSize bitPosition)
    {
        BitSize endBitPosition = bitPosition;
        endBitPosition += detail::bitSizeOf(view.field(), endBitPosition);
        return endBitPosition - bitPosition;
    }

    static void write(BitStreamWriter& writer, const View<TestObject>& view)
    {
        detail::write(writer, view.field());
    }

    static View<TestObject> read(BitStreamReader& reader, TestObject& data)
    {
        View<TestObject> view(data);
        detail::read(reader, data.field);
        return view;
    }

    static void initContext(PackingContext& packingContext, const View<TestObject>& view)
    {
        detail::initContext(packingContext.field, view.field());
    }

    static BitSize bitSizeOf(PackingContext& packingContext, const View<TestObject>& view, BitSize bitPosition)
    {
        BitSize endBitPosition = bitPosition;
        endBitPosition += detail::bitSizeOf(packingContext.field, view.field(), endBitPosition);
        return endBitPosition - bitPosition;
    }

    static void write(PackingContext& packingContext, BitStreamWriter& writer, const View<TestObject>& view)
    {
        detail::write(packingContext.field, writer, view.field());
    }

    static void read(PackingContext& packingContext, BitStreamReader& reader, TestObject& data)
    {

        detail::read(packingContext.field, reader, data.field);
    }
};

template <>
struct ObjectTraits<EmptyTestObject>
{
    static BitSize bitSizeOf(const View<EmptyTestObject>&, BitSize)
    {
        return 0;
    }

    static void write(BitStreamWriter&, const View<EmptyTestObject>&)
    {}

    static View<EmptyTestObject> read(BitStreamReader&, EmptyTestObject& data)
    {
        return View<EmptyTestObject>(data);
    }
};

template <>
struct ObjectTraits<NestedArrayObject>
{
    static View<NestedArrayObject> read(BitStreamReader& reader, NestedArrayObject& data)
    {
        View<NestedArrayObject> view(data);
        detail::readPacked<detail::ArrayType::AUTO>(reader, data.values);
        return view;
    }
};

} // namespace detail

struct VarDynInt16ArrayTraits
{
    using OwnerType = VarDynInt16Owner;

    static View<DynInt16> at(const VarDynInt16Owner& owner, const DynInt16& element, size_t)
    {
        return View<DynInt16>(element, owner.numBits);
    }

    static void read(BitStreamReader& reader, const VarDynInt16Owner& owner, DynInt16& element, size_t)
    {
        detail::read(reader, element, owner.numBits);
    }

    static void read(detail::DeltaContext& context, BitStreamReader& reader, const VarDynInt16Owner& owner,
            DynInt16& element, size_t)
    {
        detail::read(context, reader, element, owner.numBits);
    }
};

TEST(ArrayViewTest, boolArray)
{
    Vector<Bool> rawArray1{true, false};
    Vector<Bool> rawArray2{true, true};

    ArrayView<const Bool> array1(rawArray1);
    ASSERT_EQ(rawArray1.at(0), array1.at(0));
    ASSERT_EQ(rawArray1.at(1), array1.at(1));

    ArrayView<const Bool> array2(rawArray2);
    ASSERT_FALSE(array1 == array2);
    ASSERT_TRUE(array1 != array2);
    ASSERT_LT(array1, array2);

    const BitSize bitSize = detail::bitSizeOf<detail::ArrayType::AUTO>(array1);
    BitBuffer buffer(bitSize);
    BitStreamWriter writer(buffer);
    detail::write<detail::ArrayType::AUTO>(writer, array1);
    ASSERT_EQ(bitSize, writer.getBitPosition());

    BitStreamReader reader(buffer);
    Vector<Bool> readRawArray;
    detail::read<detail::ArrayType::AUTO>(reader, readRawArray);
    ASSERT_EQ(bitSize, reader.getBitPosition());
    ASSERT_EQ(rawArray1, readRawArray);
    ASSERT_EQ(rawArray1.size() * sizeof(Bool), reader.getMemoryUsed());

    const std::array<uint8_t, 10> buffer2{
            0xFF, 0xFF, 0xFF, 0x3F, // big array size
    };
    BitStreamReader reader2(buffer2.data(), buffer2.size());
    ASSERT_THROW(detail::read<detail::ArrayType::AUTO>(reader2, readRawArray), CppRuntimeException);
}

TEST(ArrayViewTest, boolPackedArray)
{
    Vector<Bool> rawArray{true, false, true, false, true};
    ArrayView<const Bool> array(rawArray);

    const BitSize packedBitSize = detail::bitSizeOfPacked<detail::ArrayType::AUTO>(array);
    BitBuffer buffer(packedBitSize);
    BitStreamWriter writer(buffer);
    detail::writePacked<detail::ArrayType::AUTO>(writer, array);
    ASSERT_EQ(packedBitSize, writer.getBitPosition());

    BitStreamReader reader(buffer);
    Vector<Bool> readRawArray;
    detail::readPacked<detail::ArrayType::AUTO>(reader, readRawArray, rawArray.size());
    ASSERT_EQ(packedBitSize, reader.getBitPosition());
    ASSERT_EQ(rawArray, readRawArray);
    ASSERT_EQ(rawArray.size() * sizeof(Bool), reader.getMemoryUsed());

    const std::array<uint8_t, 10> buffer2{
            0xFF, 0xFF, 0xFF, 0x3F, // big array size
    };
    BitStreamReader reader2(buffer2.data(), buffer2.size());
    ASSERT_THROW(detail::readPacked<detail::ArrayType::AUTO>(reader2, readRawArray), CppRuntimeException);
}

TEST(ArrayViewTest, int8Array)
{
    Vector<Int8> rawArray1{0, 13};
    Vector<Int8> rawArray2{0, 42};

    ArrayView<const Int8> array1(rawArray1);
    ASSERT_EQ(rawArray1.at(0), array1.at(0));
    ASSERT_EQ(rawArray1.at(1), array1.at(1));

    ArrayView<const Int8> array2(rawArray2);
    ASSERT_FALSE(array1 == array2);
    ASSERT_TRUE(array1 != array2);
    ASSERT_LT(array1, array2);

    const BitSize bitSize = detail::bitSizeOf<detail::ArrayType::AUTO>(array1);
    BitBuffer buffer(bitSize);
    BitStreamWriter writer(buffer);
    detail::write<detail::ArrayType::AUTO>(writer, array1);
    ASSERT_EQ(bitSize, writer.getBitPosition());

    BitStreamReader reader(buffer);
    Vector<Int8> readRawArray;
    detail::read<detail::ArrayType::AUTO>(reader, readRawArray);
    ASSERT_EQ(bitSize, reader.getBitPosition());
    ASSERT_EQ(rawArray1, readRawArray);
    ASSERT_EQ(rawArray1.size() * sizeof(Int8), reader.getMemoryUsed());

    const std::array<uint8_t, 10> buffer2{
            0xFF, 0xFF, 0xFF, 0x3F, // big array size
    };
    BitStreamReader reader2(buffer2.data(), buffer2.size());
    ASSERT_THROW(detail::read<detail::ArrayType::AUTO>(reader2, readRawArray), CppRuntimeException);
}

TEST(ArrayViewTest, int8PackedArray)
{
    Vector<Int8> rawArray = {-4, -3, -1, 0, 2, 4, 6, 8, 10, 10, 11};
    ArrayView<const Int8> array(rawArray);

    static_assert(detail::is_packable_v<Int8>, "shall be packable");
    static_assert(detail::is_packable_v<const Int8>, "shall be packable");

    // maxBitNumber == 2
    // packingDescriptor 7 + firstElement 8 + 10 * (maxBitNumber 2 + 1)
    static constexpr BitSize packedBitSize = 45;
    ASSERT_EQ(packedBitSize, detail::bitSizeOfPacked<detail::ArrayType::NORMAL>(array));

    BitBuffer buffer(packedBitSize);
    BitStreamWriter writer(buffer);
    detail::writePacked<detail::ArrayType::NORMAL>(writer, array);
    ASSERT_EQ(packedBitSize, writer.getBitPosition());

    BitStreamReader reader(buffer);
    Vector<Int8> readRawArray;

    ASSERT_THROW(
            detail::readPacked<detail::ArrayType::NORMAL>(reader, readRawArray, 9999), CppRuntimeException);

    reader.setBitPosition(0);
    detail::readPacked<detail::ArrayType::NORMAL>(reader, readRawArray, rawArray.size());
    ASSERT_EQ(rawArray, readRawArray);

    ASSERT_EQ(rawArray.size(), array.size());
    ASSERT_FALSE(array.empty());

    Vector<Int8> emptyRawArray;
    ArrayView<const Int8> emptyArray(emptyRawArray);
    ASSERT_TRUE(emptyArray.empty());

    ASSERT_THROW(emptyArray.front(), CppRuntimeException);

    ASSERT_EQ(rawArray.front(), array.front());
    ASSERT_EQ(rawArray.back(), array.back());

    auto it = array.begin();
    ASSERT_EQ(-4, *it);
    ASSERT_EQ(-1, it[2]);
    it += 2;
    ASSERT_EQ(-1, *it);
    ASSERT_EQ(-3, it[-1]);
    it -= 1;
    ASSERT_EQ(-3, *it);
    auto otherIt = it + 2;
    ASSERT_EQ(0, *otherIt);
    ASSERT_EQ(2, *(++otherIt));
    ASSERT_EQ(2, *(otherIt++));
    ASSERT_EQ(4, *otherIt);
    ASSERT_EQ(2, *(--otherIt));
    ASSERT_EQ(2, *(otherIt--));
    ASSERT_EQ(0, *otherIt);
    otherIt = 2 + it;
    ASSERT_EQ(0, *otherIt);
    otherIt = it - 1;
    ASSERT_EQ(-4, *otherIt);
    ASSERT_EQ(1, it - otherIt);
    ASSERT_EQ(-1, otherIt - it);
    ASSERT_EQ(array.size(), array.end() - array.begin());

    ASSERT_TRUE(otherIt == array.begin());
    ASSERT_FALSE(otherIt == array.end());

    ASSERT_TRUE(otherIt != array.end());
    ASSERT_FALSE(otherIt != array.begin());

    ASSERT_TRUE(otherIt < array.end());
    ASSERT_FALSE(array.end() < otherIt);

    ASSERT_TRUE(array.end() > array.begin());
    ASSERT_FALSE(array.begin() > array.end());

    ASSERT_TRUE(array.begin() <= array.end());
    ASSERT_TRUE(array.begin() <= array.begin());
    ASSERT_FALSE(array.end() <= array.begin());

    ASSERT_TRUE(array.end() >= array.begin());
    ASSERT_TRUE(array.end() >= array.end());
    ASSERT_FALSE(array.begin() >= array.end());

    size_t i = 0;
    for (auto element : array)
    {
        ASSERT_EQ(rawArray[i++], element);
    }

    i = array.size() - 1;
    for (auto rit = array.rbegin(); rit < array.rend(); ++rit)
    {
        ASSERT_EQ(rawArray[i--], *rit);
    }

    auto foundIt = std::find_if(array.begin(), array.end(), [](auto value) {
        return value > 0;
    });
    ASSERT_NE(array.end(), foundIt);
    ASSERT_EQ(2, *foundIt);
}

TEST(ArrayViewTest, fixedDynInt16Array)
{
    Vector<Int<9>> rawArray1{-2, 13};
    Vector<Int<9>> rawArray2{-2, 42};

    ArrayView<const Int<9>> array1(rawArray1);
    ASSERT_EQ(rawArray1.at(0), array1.at(0));
    ASSERT_EQ(rawArray1.at(1), array1.at(1));

    ArrayView<const Int<9>> array2(rawArray2);
    ASSERT_FALSE(array1 == array2);
    ASSERT_TRUE(array1 != array2);
    ASSERT_LT(array1, array2);

    const BitSize bitSize = detail::bitSizeOf<detail::ArrayType::AUTO>(array1);
    BitBuffer buffer(bitSize);
    BitStreamWriter writer(buffer);
    detail::write<detail::ArrayType::AUTO>(writer, array1);
    ASSERT_EQ(bitSize, writer.getBitPosition());

    BitStreamReader reader(buffer);
    Vector<Int<9>> readRawArray;
    detail::read<detail::ArrayType::AUTO>(reader, readRawArray, rawArray1.size());
    ASSERT_EQ(bitSize, reader.getBitPosition());
    ASSERT_EQ(rawArray1, readRawArray);
    ASSERT_EQ(rawArray1.size() * sizeof(Int<9>), reader.getMemoryUsed());

    const std::array<uint8_t, 10> buffer2{
            0xFF, 0xFF, 0xFF, 0x3F, // big array size
    };
    BitStreamReader reader2(buffer2.data(), buffer2.size());
    ASSERT_THROW(detail::read<detail::ArrayType::AUTO>(reader2, readRawArray), CppRuntimeException);
}

TEST(ArrayViewTest, variableDynInt16Array)
{
    Vector<DynInt16> rawArray1{-2, 13};
    Vector<DynInt16> rawArray2{-2, 42};

    VarDynInt16Owner owner;

    ArrayView<const DynInt16, VarDynInt16ArrayTraits> array1(rawArray1, owner);
    ASSERT_EQ(rawArray1.at(0), array1.at(0).value());
    ASSERT_EQ(rawArray1.at(1), array1.at(1).value());

    ArrayView<const DynInt16, VarDynInt16ArrayTraits> array2(rawArray2, owner);
    ASSERT_FALSE(array1 == array2);
    ASSERT_TRUE(array1 != array2);
    ASSERT_LT(array1, array2);

    const BitSize bitSize = detail::bitSizeOf<detail::ArrayType::AUTO>(array1);
    BitBuffer buffer(bitSize);
    BitStreamWriter writer(buffer);
    detail::write<detail::ArrayType::AUTO>(writer, array1);
    ASSERT_EQ(bitSize, writer.getBitPosition());

    BitStreamReader reader(buffer);
    Vector<DynInt16> readRawArray;
    detail::readWithTraits<detail::ArrayType::AUTO, VarDynInt16ArrayTraits>(
            reader, readRawArray, owner, rawArray1.size());
    ASSERT_EQ(bitSize, reader.getBitPosition());
    ASSERT_EQ(rawArray1, readRawArray);
    ASSERT_EQ(rawArray1.size() * sizeof(DynInt16), reader.getMemoryUsed());

    const std::array<uint8_t, 10> buffer2{
            0xFF, 0xFF, 0xFF, 0x3F, // big array size
    };
    BitStreamReader reader2(buffer2.data(), buffer2.size());
    ASSERT_THROW((detail::readWithTraits<detail::ArrayType::AUTO, VarDynInt16ArrayTraits>(
                         reader2, readRawArray, owner)),
            CppRuntimeException);
}

TEST(ArrayViewTest, variableDynInt16PackedArray)
{
    Vector<DynInt16> rawArray{-2, 0, 2, 4, 6, 8, 10};

    VarDynInt16Owner owner;
    ArrayView<const DynInt16, VarDynInt16ArrayTraits> array(rawArray, owner);

    // maxBitNumber == 2
    // packingDescriptor 7 + firstElement 10 + 6 * (maxBitNumber 2 + 1)
    const BitSize packedBitSize = 35;
    ASSERT_EQ(packedBitSize, detail::bitSizeOfPacked<detail::ArrayType::NORMAL>(array));

    BitBuffer buffer(packedBitSize);
    BitStreamWriter writer(buffer);
    detail::writePacked<detail::ArrayType::NORMAL>(writer, array);
    ASSERT_EQ(packedBitSize, writer.getBitPosition());

    BitStreamReader reader(buffer);
    Vector<DynInt16> readRawArray;
    detail::readPackedWithTraits<detail::ArrayType::NORMAL, VarDynInt16ArrayTraits>(
            reader, readRawArray, owner, rawArray.size());
    ASSERT_EQ(packedBitSize, reader.getBitPosition());
    ASSERT_EQ(rawArray, readRawArray);
    ASSERT_EQ(rawArray.size() * sizeof(DynInt16), reader.getMemoryUsed());

    reader.setBitPosition(0);
    ASSERT_THROW((detail::readWithTraits<detail::ArrayType::NORMAL, VarDynInt16ArrayTraits>(
                         reader, readRawArray, owner, 9999)),
            CppRuntimeException);
}

TEST(ArrayViewTest, varUInt16Array)
{
    Vector<VarUInt16> rawArray1{0, 13};
    Vector<VarUInt16> rawArray2{0, 42};

    ArrayView<const VarUInt16> array1(rawArray1);
    ASSERT_EQ(rawArray1.at(0), array1.at(0));
    ASSERT_EQ(rawArray1.at(1), array1.at(1));

    ArrayView<const VarUInt16> array2(rawArray2);
    ASSERT_FALSE(array1 == array2);
    ASSERT_TRUE(array1 != array2);
    ASSERT_LT(array1, array2);

    const BitSize bitSize = detail::bitSizeOf<detail::ArrayType::AUTO>(array1);
    BitBuffer buffer(bitSize);
    BitStreamWriter writer(buffer);
    detail::write<detail::ArrayType::AUTO>(writer, array1);
    ASSERT_EQ(bitSize, writer.getBitPosition());

    BitStreamReader reader(buffer);
    Vector<VarUInt16> readRawArray;
    detail::read<detail::ArrayType::AUTO>(reader, readRawArray, rawArray1.size());
    ASSERT_EQ(bitSize, reader.getBitPosition());
    ASSERT_EQ(rawArray1, readRawArray);
    ASSERT_EQ(rawArray1.size() * sizeof(VarUInt16), reader.getMemoryUsed());

    const std::array<uint8_t, 10> buffer2{
            0xFF, 0xFF, 0xFF, 0x3F, // big array size
    };
    BitStreamReader reader2(buffer2.data(), buffer2.size());
    ASSERT_THROW((detail::read<detail::ArrayType::AUTO>(reader2, readRawArray)), CppRuntimeException);
}

TEST(ArrayViewTest, varUInt16PackedArray)
{
    Vector<VarUInt16> rawArray{0, 2, 4, 6, 8, 10, 12};
    ArrayView<const VarUInt16> array(rawArray);

    const BitSize packedBitSize = detail::bitSizeOfPacked<detail::ArrayType::AUTO>(array);
    BitBuffer buffer(packedBitSize);
    BitStreamWriter writer(buffer);
    detail::writePacked<detail::ArrayType::AUTO>(writer, array);
    ASSERT_EQ(packedBitSize, writer.getBitPosition());

    BitStreamReader reader(buffer);
    Vector<VarUInt16> readRawArray;
    detail::readPacked<detail::ArrayType::AUTO>(reader, readRawArray, rawArray.size());
    ASSERT_EQ(packedBitSize, reader.getBitPosition());
    ASSERT_EQ(rawArray, readRawArray);
    ASSERT_EQ(rawArray.size() * sizeof(VarUInt16), reader.getMemoryUsed());

    const std::array<uint8_t, 10> buffer2{
            0xFF, 0xFF, 0xFF, 0x3F, // big array size
    };
    BitStreamReader reader2(buffer2.data(), buffer2.size());
    ASSERT_THROW((detail::readPacked<detail::ArrayType::AUTO>(reader2, readRawArray)), CppRuntimeException);
}

TEST(ArrayViewTest, float16Array)
{
    Vector<Float16> rawArray1{-9.0F, 0.0F, 10.0F};
    Vector<Float16> rawArray2{-9.0F, 0.0F, 10.1F};

    ArrayView<const Float16> array1(rawArray1);
    ArrayView<const Float16> array2(rawArray2);

    ASSERT_EQ(16, ArrayTraits<Float16>::bitSizeOf());

    ASSERT_LT(array1, array2);
    ASSERT_GT(array2, array1);

    const BitSize bitSize = detail::bitSizeOf<detail::ArrayType::AUTO>(array1);
    BitBuffer buffer(bitSize);
    BitStreamWriter writer(buffer);
    detail::write<detail::ArrayType::AUTO>(writer, array1);
    ASSERT_EQ(bitSize, writer.getBitPosition());

    BitStreamReader reader(buffer);
    Vector<Float16> readRawArray;
    detail::read<detail::ArrayType::AUTO>(reader, readRawArray, rawArray1.size());
    ASSERT_EQ(bitSize, reader.getBitPosition());
    ASSERT_EQ(rawArray1, readRawArray);
    ASSERT_EQ(rawArray1.size() * sizeof(Float16), reader.getMemoryUsed());

    const std::array<uint8_t, 10> buffer2{
            0xFF, 0xFF, 0xFF, 0x3F, // big array size
    };
    BitStreamReader reader2(buffer2.data(), buffer2.size());
    ASSERT_THROW((detail::read<detail::ArrayType::AUTO>(reader2, readRawArray)), CppRuntimeException);
}

TEST(ArrayViewTest, bytesArray)
{
    Vector<Bytes> rawArray1{{{{1, 255}}, {{127, 128}}}};
    Vector<Bytes> rawArray2{{{{1, 255}}, {{127, 129}}}};

    ArrayView<const Bytes> array1(rawArray1);
    ArrayView<const Bytes> array2(rawArray2);

    ASSERT_TRUE(std::equal(
            rawArray1.begin(), rawArray1.end(), array1.zserioData().begin(), array1.zserioData().end()));

    constexpr bool isSpan = std::is_same_v<Span<const uint8_t>, decltype(array1.at(0))>;
    ASSERT_TRUE(isSpan);

    ASSERT_TRUE(std::equal(
            rawArray1.at(0).begin(), rawArray1.at(0).end(), array1.at(0).begin(), array1.at(0).end()));
    ASSERT_TRUE(std::equal(
            rawArray1.at(1).begin(), rawArray1.at(1).end(), array1.at(1).begin(), array1.at(1).end()));

    ASSERT_NE(array1, array2);
    ASSERT_LT(array1, array2);

    const BitSize bitSize = detail::bitSizeOf<detail::ArrayType::AUTO>(array1);
    BitBuffer buffer(bitSize);
    BitStreamWriter writer(buffer);
    detail::write<detail::ArrayType::AUTO>(writer, array1);
    ASSERT_EQ(bitSize, writer.getBitPosition());

    BitStreamReader reader(buffer);
    Vector<Bytes> readRawArray;
    detail::read<detail::ArrayType::AUTO>(reader, readRawArray, rawArray1.size());
    ASSERT_EQ(bitSize, reader.getBitPosition());
    ASSERT_EQ(rawArray1, readRawArray);
    ASSERT_EQ(rawArray1.size() * sizeof(Bytes), reader.getMemoryUsed());

    const std::array<uint8_t, 10> buffer2{
            0xFF, 0xFF, 0xFF, 0x3F, // big array size
    };
    BitStreamReader reader2(buffer2.data(), buffer2.size());
    ASSERT_THROW((detail::read<detail::ArrayType::AUTO>(reader2, readRawArray)), CppRuntimeException);
}

TEST(ArrayViewTest, stringArray)
{
    Vector<std::string> rawArray1 = {"String0", "String1", "String2"};
    Vector<std::string> rawArray2 = {"String0", "String1", "String3"};

    ArrayView<const std::string> array1(rawArray1);
    ArrayView<const std::string> array2(rawArray2);

    constexpr bool isStringView = std::is_same_v<std::string_view, decltype(array1.at(0))>;
    ASSERT_TRUE(isStringView);

    ASSERT_EQ(rawArray1.at(0), array1.at(0));
    ASSERT_EQ(rawArray1.at(1), array1.at(1));
    ASSERT_EQ(rawArray1.at(2), array1.at(2));

    ASSERT_NE(array1, array2);
    ASSERT_LT(array1, array2);

    const BitSize bitSize = detail::bitSizeOf<detail::ArrayType::AUTO>(array1);
    BitBuffer buffer(bitSize);
    BitStreamWriter writer(buffer);
    detail::write<detail::ArrayType::AUTO>(writer, array1);
    ASSERT_EQ(bitSize, writer.getBitPosition());

    BitStreamReader reader(buffer);
    Vector<std::string> readRawArray;
    detail::read<detail::ArrayType::AUTO>(reader, readRawArray, rawArray1.size());
    ASSERT_EQ(bitSize, reader.getBitPosition());
    ASSERT_EQ(rawArray1, readRawArray);
    ASSERT_EQ(rawArray1.size() * sizeof(std::string), reader.getMemoryUsed());

    const std::array<uint8_t, 10> buffer2{
            0xFF, 0xFF, 0xFF, 0x3F, // big array size
    };
    BitStreamReader reader2(buffer2.data(), buffer2.size());
    ASSERT_THROW((detail::read<detail::ArrayType::AUTO>(reader2, readRawArray)), CppRuntimeException);
}

TEST(ArrayViewTest, testObjectArray)
{
    Vector<TestObject> rawArray1{TestObject{0}, TestObject{13}};
    Vector<TestObject> rawArray2{TestObject{0}, TestObject{42}};

    ArrayView<const TestObject> array1(rawArray1);
    ASSERT_EQ(rawArray1.at(0).field, array1.at(0).field());
    ASSERT_EQ(rawArray1.at(1).field, array1.at(1).field());

    ArrayView<const TestObject> array2(rawArray2);

    ASSERT_FALSE(array1 == array2);
    ASSERT_TRUE(array1 != array2);
    ASSERT_LT(array1, array2);

    const std::array<uint8_t, 10> buffer2{
            0xFF, 0xFF, 0xFF, 0x3F, // big array size
    };
    Vector<TestObject> readRawArray2;
    BitStreamReader reader2(buffer2.data(), buffer2.size());
    ASSERT_THROW((detail::read<detail::ArrayType::AUTO>(reader2, readRawArray2)), CppRuntimeException);

    const BitSize bitSize = detail::bitSizeOf<detail::ArrayType::AUTO>(array1);
    BitBuffer buffer(bitSize);
    BitStreamWriter writer(buffer);
    detail::write<detail::ArrayType::AUTO>(writer, array1);
    ASSERT_EQ(bitSize, writer.getBitPosition());

    BitStreamReader reader(buffer);
    Vector<TestObject> readRawArray;
    detail::read<detail::ArrayType::AUTO>(reader, readRawArray);
    ASSERT_EQ(bitSize, reader.getBitPosition());
    ASSERT_EQ(rawArray1, readRawArray);
    ASSERT_EQ(rawArray1.size() * sizeof(TestObject), reader.getMemoryUsed());

    ASSERT_FALSE(array1.empty());
    ASSERT_EQ(0, array1.front().field());
    ASSERT_EQ(13, array1.back().field());

    size_t i = 0;
    for (auto object : array1)
    {
        ASSERT_EQ(i++ == 0 ? 0 : 13, object.field());
    }

    TestObject object{13};
    zserio::View view(object);
    ASSERT_EQ(view, *(array1.begin() + 1));
    ASSERT_EQ(0, array1.begin()->field());
    ASSERT_EQ(view, array1.begin()[1]);
    ASSERT_EQ(array1.begin(), array1.end() - 2);
    ASSERT_EQ(*array1.begin(), *(array1.end() - 2));
    ASSERT_EQ(array1.size(), array1.end() - array1.begin());

    auto foundIt = std::find_if(array1.begin(), array1.end(), [](const zserio::View<TestObject>& element) {
        return element.field() != 0;
    });
    ASSERT_NE(array1.end(), foundIt);
    ASSERT_EQ(array1.at(1), *foundIt);

    auto notFoundIt = std::find_if(array1.begin(), array1.end(), [](const zserio::View<TestObject>& element) {
        return element.field() > 13;
    });
    ASSERT_EQ(array1.end(), notFoundIt);
}

TEST(ArrayViewTest, testObjectPackedArray)
{
    Vector<TestObject> rawArray{TestObject{0}, TestObject{2}, TestObject{4}, TestObject{6}, TestObject{8}};
    ArrayView<const TestObject> array(rawArray);

    static_assert(detail::is_packable_v<TestObject>, "shall be packable");
    static_assert(detail::is_packable_v<const TestObject>, "shall be packable");

    // maxBitNumber == 2
    // packingDescriptor 7 + firstElement 32 + 4 * (maxBitNumber 2 + 1)
    const BitSize packedBitSize = 51;
    ASSERT_EQ(packedBitSize, detail::bitSizeOfPacked<detail::ArrayType::NORMAL>(array));

    BitBuffer buffer(packedBitSize);
    BitStreamWriter writer(buffer);
    detail::writePacked<detail::ArrayType::NORMAL>(writer, array);
    ASSERT_EQ(packedBitSize, writer.getBitPosition());

    BitStreamReader reader(buffer);
    Vector<TestObject> readRawArray;
    detail::readPacked<detail::ArrayType::NORMAL>(reader, readRawArray, rawArray.size());
    ASSERT_EQ(packedBitSize, reader.getBitPosition());
    ASSERT_EQ(rawArray, readRawArray);
    ASSERT_EQ(rawArray.size() * sizeof(TestObject), reader.getMemoryUsed());

    reader.setBitPosition(0);
    ASSERT_THROW(
            (detail::readPacked<detail::ArrayType::NORMAL>(reader, readRawArray, 9999)), CppRuntimeException);
}

TEST(ArrayViewTest, packedArrayMemoryLimit)
{
    Vector<UInt32> rawArray{100, 101, 102, 103, 104, 105, 106, 107, 108, 109};
    ArrayView<const UInt32> array(rawArray);
    const uint64_t neededMemory = rawArray.size() * sizeof(UInt32);

    const BitSize packedBitSize = detail::bitSizeOfPacked<detail::ArrayType::AUTO>(array);
    BitBuffer buffer(packedBitSize);
    BitStreamWriter writer(buffer);
    detail::writePacked<detail::ArrayType::AUTO>(writer, array);

    // limit which is exactly enough
    {
        ReadLimits readLimits;
        readLimits.setMemoryLimit(neededMemory);
        BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
        Vector<UInt32> readRawArray;
        detail::readPacked<detail::ArrayType::AUTO>(reader, readRawArray);
        ASSERT_EQ(rawArray, readRawArray);
        ASSERT_EQ(neededMemory, reader.getMemoryUsed());
    }

    // limit which is one byte too small
    {
        ReadLimits readLimits;
        readLimits.setMemoryLimit(neededMemory - 1);
        BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
        Vector<UInt32> readRawArray;
        try
        {
            detail::readPacked<detail::ArrayType::AUTO>(reader, readRawArray);
            FAIL() << "Expected CppRuntimeException!";
        }
        catch (const CppRuntimeException& exception)
        {
            ASSERT_STREQ("BitStreamReader: Memory limit exceeded while reading an array!", exception.what());
        }
        ASSERT_TRUE(readRawArray.empty());
        ASSERT_EQ(0, reader.getMemoryUsed());
    }

    // limit switched off
    {
        ReadLimits readLimits;
        readLimits.setMemoryLimit(ReadLimits::UNLIMITED);
        BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
        Vector<UInt32> readRawArray;
        detail::readPacked<detail::ArrayType::AUTO>(reader, readRawArray);
        ASSERT_EQ(rawArray, readRawArray);
        ASSERT_EQ(neededMemory, reader.getMemoryUsed());
    }
}

TEST(ArrayViewTest, packedArrayMemoryLimitSharedByArrays)
{
    Vector<UInt16> rawArray{10, 11, 12, 13, 14};
    ArrayView<const UInt16> array(rawArray);
    const uint64_t neededMemory = rawArray.size() * sizeof(UInt16);

    const BitSize packedBitSize = detail::bitSizeOfPacked<detail::ArrayType::NORMAL>(array);
    BitBuffer buffer(2 * packedBitSize);
    BitStreamWriter writer(buffer);
    detail::writePacked<detail::ArrayType::NORMAL>(writer, array);
    detail::writePacked<detail::ArrayType::NORMAL>(writer, array);

    ReadLimits readLimits;
    readLimits.setMemoryLimit(2 * neededMemory);
    BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
    Vector<UInt16> readRawArray1;
    detail::readPacked<detail::ArrayType::NORMAL>(reader, readRawArray1, rawArray.size());
    Vector<UInt16> readRawArray2;
    detail::readPacked<detail::ArrayType::NORMAL>(reader, readRawArray2, rawArray.size());
    ASSERT_EQ(rawArray, readRawArray1);
    ASSERT_EQ(rawArray, readRawArray2);
    ASSERT_EQ(2 * neededMemory, reader.getMemoryUsed());

    // reading the same data again charges it again
    reader.setBitPosition(0);
    Vector<UInt16> readRawArray3;
    ASSERT_THROW((detail::readPacked<detail::ArrayType::NORMAL>(reader, readRawArray3, rawArray.size())),
            CppRuntimeException);
}

TEST(ArrayViewTest, packedObjectArrayMemoryLimit)
{
    Vector<TestObject> rawArray{TestObject{0xAB}, TestObject{0xCD}, TestObject{0xEF}};
    ArrayView<const TestObject> array(rawArray);
    const uint64_t neededMemory = rawArray.size() * sizeof(TestObject);

    const BitSize packedBitSize = detail::bitSizeOfPacked<detail::ArrayType::AUTO>(array);
    BitBuffer buffer(packedBitSize);
    BitStreamWriter writer(buffer);
    detail::writePacked<detail::ArrayType::AUTO>(writer, array);

    ReadLimits readLimits;
    readLimits.setMemoryLimit(neededMemory);
    {
        BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
        Vector<TestObject> readRawArray;
        detail::readPacked<detail::ArrayType::AUTO>(reader, readRawArray);
        ASSERT_EQ(rawArray, readRawArray);
        ASSERT_EQ(neededMemory, reader.getMemoryUsed());
    }

    readLimits.setMemoryLimit(neededMemory - 1);
    {
        BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
        Vector<TestObject> readRawArray;
        ASSERT_THROW((detail::readPacked<detail::ArrayType::AUTO>(reader, readRawArray)), CppRuntimeException);
    }
}

TEST(ArrayViewTest, arrayMemoryLimit)
{
    Vector<UInt32> rawArray{100, 101, 102, 103, 104, 105, 106, 107, 108, 109};
    ArrayView<const UInt32> array(rawArray);
    const uint64_t neededMemory = rawArray.size() * sizeof(UInt32);

    const BitSize bitSize = detail::bitSizeOf<detail::ArrayType::AUTO>(array);
    BitBuffer buffer(bitSize);
    BitStreamWriter writer(buffer);
    detail::write<detail::ArrayType::AUTO>(writer, array);

    // limit which is exactly enough
    {
        ReadLimits readLimits;
        readLimits.setMemoryLimit(neededMemory);
        BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
        Vector<UInt32> readRawArray;
        detail::read<detail::ArrayType::AUTO>(reader, readRawArray);
        ASSERT_EQ(rawArray, readRawArray);
        ASSERT_EQ(neededMemory, reader.getMemoryUsed());
    }

    // limit which is one byte too small
    {
        ReadLimits readLimits;
        readLimits.setMemoryLimit(neededMemory - 1);
        BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
        Vector<UInt32> readRawArray;
        try
        {
            detail::read<detail::ArrayType::AUTO>(reader, readRawArray);
            FAIL() << "Expected CppRuntimeException!";
        }
        catch (const CppRuntimeException& exception)
        {
            ASSERT_STREQ("BitStreamReader: Memory limit exceeded while reading an array!", exception.what());
        }
        ASSERT_TRUE(readRawArray.empty());
        ASSERT_EQ(0, reader.getMemoryUsed());
    }

    // limit switched off
    {
        ReadLimits readLimits;
        readLimits.setMemoryLimit(ReadLimits::UNLIMITED);
        BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
        Vector<UInt32> readRawArray;
        detail::read<detail::ArrayType::AUTO>(reader, readRawArray);
        ASSERT_EQ(rawArray, readRawArray);
        ASSERT_EQ(neededMemory, reader.getMemoryUsed());
    }
}

TEST(ArrayViewTest, implicitArrayMemoryLimit)
{
    Vector<UInt8> rawArray{1, 2, 3, 4, 5, 6, 7, 8};
    ArrayView<const UInt8> array(rawArray);
    const uint64_t neededMemory = rawArray.size() * sizeof(UInt8);

    const BitSize bitSize = detail::bitSizeOf<detail::ArrayType::IMPLICIT>(array);
    BitBuffer buffer(bitSize);
    BitStreamWriter writer(buffer);
    detail::write<detail::ArrayType::IMPLICIT>(writer, array);

    ReadLimits readLimits;
    readLimits.setMemoryLimit(neededMemory);
    {
        BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
        Vector<UInt8> readRawArray;
        detail::read<detail::ArrayType::IMPLICIT>(reader, readRawArray);
        ASSERT_EQ(rawArray, readRawArray);
        ASSERT_EQ(neededMemory, reader.getMemoryUsed());
    }

    readLimits.setMemoryLimit(neededMemory - 1);
    {
        BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
        Vector<UInt8> readRawArray;
        ASSERT_THROW(detail::read<detail::ArrayType::IMPLICIT>(reader, readRawArray), CppRuntimeException);
    }
}

TEST(ArrayViewTest, objectArrayMemoryLimit)
{
    Vector<TestObject> rawArray{TestObject{0xAB}, TestObject{0xCD}, TestObject{0xEF}};
    ArrayView<const TestObject> array(rawArray);
    const uint64_t neededMemory = rawArray.size() * sizeof(TestObject);

    const BitSize bitSize = detail::bitSizeOf<detail::ArrayType::NORMAL>(array);
    BitBuffer buffer(bitSize);
    BitStreamWriter writer(buffer);
    detail::write<detail::ArrayType::NORMAL>(writer, array);

    ReadLimits readLimits;
    readLimits.setMemoryLimit(neededMemory);
    {
        BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
        Vector<TestObject> readRawArray;
        detail::read<detail::ArrayType::NORMAL>(reader, readRawArray, rawArray.size());
        ASSERT_EQ(rawArray, readRawArray);
        ASSERT_EQ(neededMemory, reader.getMemoryUsed());
    }

    readLimits.setMemoryLimit(neededMemory - 1);
    {
        BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
        Vector<TestObject> readRawArray;
        ASSERT_THROW((detail::read<detail::ArrayType::NORMAL>(reader, readRawArray, rawArray.size())),
                CppRuntimeException);
    }
}

TEST(ArrayViewTest, emptyObjectArrayMemoryLimit)
{
    Vector<EmptyTestObject> rawArray(5);
    ArrayView<const EmptyTestObject> array(rawArray);
    const uint64_t neededMemory = rawArray.size() * sizeof(EmptyTestObject);

    const BitSize bitSize = detail::bitSizeOf<detail::ArrayType::AUTO>(array);
    ASSERT_EQ(8, bitSize); // only the array length occupies bits
    BitBuffer buffer(bitSize);
    BitStreamWriter writer(buffer);
    detail::write<detail::ArrayType::AUTO>(writer, array);

    ReadLimits readLimits;
    readLimits.setMemoryLimit(neededMemory);
    {
        BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
        Vector<EmptyTestObject> readRawArray;
        detail::read<detail::ArrayType::AUTO>(reader, readRawArray);
        ASSERT_EQ(bitSize, reader.getBitPosition());
        ASSERT_EQ(rawArray, readRawArray);
        ASSERT_EQ(neededMemory, reader.getMemoryUsed());
    }

    // a packed array of elements which cannot be packed is read as a plain array and charged once
    static_assert(!detail::is_packable_v<EmptyTestObject>, "shall not be packable");
    {
        BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
        Vector<EmptyTestObject> readRawArray;
        detail::readPacked<detail::ArrayType::AUTO>(reader, readRawArray);
        ASSERT_EQ(rawArray, readRawArray);
        ASSERT_EQ(neededMemory, reader.getMemoryUsed());
    }

    readLimits.setMemoryLimit(neededMemory - 1);
    {
        BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
        Vector<EmptyTestObject> readRawArray;
        try
        {
            detail::read<detail::ArrayType::AUTO>(reader, readRawArray);
            FAIL() << "Expected CppRuntimeException!";
        }
        catch (const CppRuntimeException& exception)
        {
            ASSERT_STREQ("BitStreamReader: Memory limit exceeded while reading an array!", exception.what());
        }
        ASSERT_TRUE(readRawArray.empty());
    }
}

TEST(ArrayViewTest, arrayMemoryLimitSharedByPlainAndPackedArrays)
{
    Vector<UInt16> rawArray{10, 11, 12, 13, 14};
    ArrayView<const UInt16> array(rawArray);
    const uint64_t neededMemory = rawArray.size() * sizeof(UInt16);

    const BitSize bitSize = detail::bitSizeOf<detail::ArrayType::NORMAL>(array);
    const BitSize packedBitSize = detail::bitSizeOfPacked<detail::ArrayType::NORMAL>(array);
    BitBuffer buffer(bitSize + packedBitSize);
    BitStreamWriter writer(buffer);
    detail::write<detail::ArrayType::NORMAL>(writer, array);
    detail::writePacked<detail::ArrayType::NORMAL>(writer, array);

    ReadLimits readLimits;
    readLimits.setMemoryLimit(2 * neededMemory);
    BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
    Vector<UInt16> readRawArray1;
    detail::read<detail::ArrayType::NORMAL>(reader, readRawArray1, rawArray.size());
    Vector<UInt16> readRawArray2;
    detail::readPacked<detail::ArrayType::NORMAL>(reader, readRawArray2, rawArray.size());
    ASSERT_EQ(rawArray, readRawArray1);
    ASSERT_EQ(rawArray, readRawArray2);
    ASSERT_EQ(2 * neededMemory, reader.getMemoryUsed());

    // reading the same data again charges it again
    reader.setBitPosition(0);
    Vector<UInt16> readRawArray3;
    ASSERT_THROW((detail::read<detail::ArrayType::NORMAL>(reader, readRawArray3, rawArray.size())),
            CppRuntimeException);
}

TEST(ArrayViewTest, arrayZeroMemoryLimit)
{
    ReadLimits readLimits;
    readLimits.setMemoryLimit(0);

    // an empty array needs no memory
    {
        Vector<UInt32> rawArray;
        ArrayView<const UInt32> array(rawArray);
        BitBuffer buffer(detail::bitSizeOf<detail::ArrayType::AUTO>(array));
        BitStreamWriter writer(buffer);
        detail::write<detail::ArrayType::AUTO>(writer, array);

        BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
        Vector<UInt32> readRawArray;
        detail::read<detail::ArrayType::AUTO>(reader, readRawArray);
        ASSERT_TRUE(readRawArray.empty());
        ASSERT_EQ(0, reader.getMemoryUsed());
    }

    // a non-empty array is refused
    {
        Vector<UInt32> rawArray{1};
        ArrayView<const UInt32> array(rawArray);
        BitBuffer buffer(detail::bitSizeOf<detail::ArrayType::AUTO>(array));
        BitStreamWriter writer(buffer);
        detail::write<detail::ArrayType::AUTO>(writer, array);

        BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
        Vector<UInt32> readRawArray;
        ASSERT_THROW(detail::read<detail::ArrayType::AUTO>(reader, readRawArray), CppRuntimeException);
    }

    // a non-empty array of elements which occupy no bits is refused as well
    {
        Vector<EmptyTestObject> rawArray(1);
        ArrayView<const EmptyTestObject> array(rawArray);
        BitBuffer buffer(detail::bitSizeOf<detail::ArrayType::AUTO>(array));
        BitStreamWriter writer(buffer);
        detail::write<detail::ArrayType::AUTO>(writer, array);

        BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
        Vector<EmptyTestObject> readRawArray;
        ASSERT_THROW(detail::read<detail::ArrayType::AUTO>(reader, readRawArray), CppRuntimeException);
    }
}

TEST(ArrayViewTest, arrayLengthBeyondBufferAndMemoryLimit)
{
    // the length is passed by the caller and exceeds both the buffer and the memory limit
    const size_t readLength = 1000;

    // elements of a constant bit size: the check against the buffer comes first
    {
        Vector<UInt32> rawArray{1, 2, 3};
        ArrayView<const UInt32> array(rawArray);
        BitBuffer buffer(detail::bitSizeOf<detail::ArrayType::NORMAL>(array));
        BitStreamWriter writer(buffer);
        detail::write<detail::ArrayType::NORMAL>(writer, array);

        ReadLimits readLimits;
        readLimits.setMemoryLimit(readLength * sizeof(UInt32) - 1);
        BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
        Vector<UInt32> readRawArray;
        try
        {
            detail::read<detail::ArrayType::NORMAL>(reader, readRawArray, readLength);
            FAIL() << "Expected CppRuntimeException!";
        }
        catch (const CppRuntimeException& exception)
        {
            ASSERT_STREQ("ArrayView: Array size exceeds available buffer!", exception.what());
        }
        ASSERT_EQ(0, reader.getMemoryUsed());
    }

    // elements of a variable bit size: only the memory limit can refuse the length before reading
    {
        Vector<TestObject> rawArray{TestObject{0xAB}, TestObject{0xCD}, TestObject{0xEF}};
        ArrayView<const TestObject> array(rawArray);
        BitBuffer buffer(detail::bitSizeOf<detail::ArrayType::NORMAL>(array));
        BitStreamWriter writer(buffer);
        detail::write<detail::ArrayType::NORMAL>(writer, array);

        ReadLimits readLimits;
        readLimits.setMemoryLimit(readLength * sizeof(TestObject) - 1);
        BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
        Vector<TestObject> readRawArray;
        try
        {
            detail::read<detail::ArrayType::NORMAL>(reader, readRawArray, readLength);
            FAIL() << "Expected CppRuntimeException!";
        }
        catch (const CppRuntimeException& exception)
        {
            ASSERT_STREQ("BitStreamReader: Memory limit exceeded while reading an array!", exception.what());
        }
        ASSERT_TRUE(readRawArray.empty());
        ASSERT_EQ(0, reader.getMemoryUsed());
    }
}

TEST(ArrayViewTest, packedArrayZeroMemoryLimit)
{
    ReadLimits readLimits;
    readLimits.setMemoryLimit(0);

    // an empty array needs no memory
    {
        Vector<UInt32> rawArray;
        ArrayView<const UInt32> array(rawArray);
        BitBuffer buffer(detail::bitSizeOfPacked<detail::ArrayType::AUTO>(array));
        BitStreamWriter writer(buffer);
        detail::writePacked<detail::ArrayType::AUTO>(writer, array);

        BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
        Vector<UInt32> readRawArray;
        detail::readPacked<detail::ArrayType::AUTO>(reader, readRawArray);
        ASSERT_TRUE(readRawArray.empty());
        ASSERT_EQ(0, reader.getMemoryUsed());
    }

    // a non-empty array is refused
    {
        Vector<UInt32> rawArray{1};
        ArrayView<const UInt32> array(rawArray);
        BitBuffer buffer(detail::bitSizeOfPacked<detail::ArrayType::AUTO>(array));
        BitStreamWriter writer(buffer);
        detail::writePacked<detail::ArrayType::AUTO>(writer, array);

        BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
        Vector<UInt32> readRawArray;
        ASSERT_THROW((detail::readPacked<detail::ArrayType::AUTO>(reader, readRawArray)), CppRuntimeException);
    }
}

TEST(ArrayViewTest, packedArraysNestedInArrayMemoryLimit)
{
    Vector<UInt16> rawInner1{1, 2, 3, 4};
    Vector<UInt16> rawInner2{10, 20, 30, 40, 50, 60};
    ArrayView<const UInt16> inner1(rawInner1);
    ArrayView<const UInt16> inner2(rawInner2);
    const uint64_t innerMemory = (rawInner1.size() + rawInner2.size()) * sizeof(UInt16);

    const BitSize bitSize = detail::bitSizeOf(VarSize(2)) +
            detail::bitSizeOfPacked<detail::ArrayType::AUTO>(inner1) +
            detail::bitSizeOfPacked<detail::ArrayType::AUTO>(inner2);
    BitBuffer buffer(bitSize);
    BitStreamWriter writer(buffer);
    detail::write(writer, VarSize(2));
    detail::writePacked<detail::ArrayType::AUTO>(writer, inner1);
    detail::writePacked<detail::ArrayType::AUTO>(writer, inner2);
    ASSERT_EQ(bitSize, writer.getBitPosition());

    ReadLimits readLimits;

    // the charges of the inner packed arrays add up in the one reader; whether the outer array is charged too
    // is not pinned here
    readLimits.setMemoryLimit(ReadLimits::UNLIMITED);
    {
        BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
        Vector<NestedArrayObject> outerRawArray;
        detail::read<detail::ArrayType::AUTO>(reader, outerRawArray);
        ASSERT_EQ(2, outerRawArray.size());
        ASSERT_EQ(rawInner1, outerRawArray[0].values);
        ASSERT_EQ(rawInner2, outerRawArray[1].values);
        ASSERT_LE(innerMemory, reader.getMemoryUsed());
    }

    // a limit below the inner charges together is refused
    readLimits.setMemoryLimit(innerMemory - 1);
    {
        BitStreamReader reader(buffer, ArrayPreallocation(), readLimits);
        Vector<NestedArrayObject> outerRawArray;
        ASSERT_THROW((detail::read<detail::ArrayType::AUTO>(reader, outerRawArray)), CppRuntimeException);
    }
}

} // namespace zserio
