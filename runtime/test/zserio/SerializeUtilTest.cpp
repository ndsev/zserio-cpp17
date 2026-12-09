#include <fstream>
#include <functional>
#include <iterator>
#include <string_view>
#include <vector>

#include "gtest/gtest.h"
#include "zserio/ArrayView.h"
#include "zserio/BitPositionUtil.h"
#include "zserio/ConstraintException.h"
#include "zserio/SerializeUtil.h"
#include "zserio/TrackingAllocator.h"
#include "zserio/Types.h"

namespace
{

struct SimpleStructure
{
    using allocator_type = std::allocator<uint8_t>;

    SimpleStructure() noexcept :
            SimpleStructure(allocator_type())
    {}

    explicit SimpleStructure(const allocator_type&) noexcept :
            numberA(),
            numberB(),
            numberC()
    {}

    explicit SimpleStructure(zserio::UInt3 numberA_, zserio::UInt8 numberB_, zserio::UInt7 numberC_) noexcept :
            numberA(numberA_),
            numberB(numberB_),
            numberC(numberC_)
    {}

    zserio::UInt3 numberA;
    zserio::UInt8 numberB;
    zserio::UInt7 numberC;
};

struct SimpleParameterizedStructure
{
    using allocator_type = std::allocator<uint8_t>;

    SimpleParameterizedStructure() noexcept :
            SimpleParameterizedStructure(allocator_type())
    {}

    explicit SimpleParameterizedStructure(const allocator_type&) noexcept :
            numberA(),
            offsetB(),
            numberB(),
            numberC(),
            numberD()
    {}

    explicit SimpleParameterizedStructure(zserio::UInt3 numberA_, zserio::UInt8 numberB_,
            zserio::UInt7 numberC_, zserio::UInt6 numberD_) noexcept :
            numberA(numberA_),
            offsetB(),
            numberB(numberB_),
            numberC(numberC_),
            numberD(numberD_)
    {}

    zserio::UInt3 numberA;
    mutable zserio::UInt16 offsetB;
    zserio::UInt8 numberB;
    zserio::UInt7 numberC;
    zserio::UInt6 numberD;
};

struct PackedArrayStructure
{
    using allocator_type = std::allocator<uint8_t>;

    PackedArrayStructure() noexcept :
            PackedArrayStructure(allocator_type())
    {}

    explicit PackedArrayStructure(const allocator_type&) noexcept :
            values()
    {}

    explicit PackedArrayStructure(zserio::Vector<zserio::UInt32> values_) :
            values(std::move(values_))
    {}

    zserio::Vector<zserio::UInt32> values;
};

// records the memory limit of the reader it is read from
struct ReadLimitsRecorder
{
    using allocator_type = std::allocator<uint8_t>;

    ReadLimitsRecorder() noexcept :
            ReadLimitsRecorder(allocator_type())
    {}

    explicit ReadLimitsRecorder(const allocator_type&) noexcept :
            memoryLimit()
    {}

    uint64_t memoryLimit;
};

} // namespace

namespace zserio
{

template <>
class View<SimpleStructure>
{
public:
    explicit View(const SimpleStructure& data) noexcept :
            m_data(data)
    {}

    zserio::UInt3 numberA() const
    {
        return m_data.numberA;
    }
    zserio::UInt8 numberB() const
    {
        return m_data.numberB;
    }
    zserio::UInt7 numberC() const
    {
        return m_data.numberC;
    }

private:
    const SimpleStructure& m_data;
};

bool operator==(const View<SimpleStructure>& ss1, const View<SimpleStructure>& ss2)
{
    return ss1.numberA() == ss2.numberA() && ss1.numberB() == ss2.numberB() && ss1.numberC() == ss2.numberC();
}

namespace detail
{

template <>
struct ObjectTraits<SimpleStructure>
{
    static void validate(const zserio::View<SimpleStructure>&, std::string_view)
    {}

    static void write(zserio::BitStreamWriter& writer, const zserio::View<SimpleStructure>& view)
    {
        detail::write(writer, view.numberA());
        detail::write(writer, view.numberB());
        detail::write(writer, view.numberC());
    }

    static View<SimpleStructure> read(zserio::BitStreamReader& reader, SimpleStructure& data)
    {
        View<SimpleStructure> view(data);

        detail::read(reader, data.numberA);
        detail::read(reader, data.numberB);
        detail::read(reader, data.numberC);

        return view;
    }

    static BitSize bitSizeOf(const zserio::View<SimpleStructure>& view, BitSize bitPosition)
    {
        BitSize endBitPosition = bitPosition;

        endBitPosition += detail::bitSizeOf(view.numberA());
        endBitPosition += detail::bitSizeOf(view.numberB());
        endBitPosition += detail::bitSizeOf(view.numberC());

        return endBitPosition - bitPosition;
    }
};

} // namespace detail

template <>
class View<SimpleParameterizedStructure>
{
public:
    explicit View(const SimpleParameterizedStructure& data, zserio::UInt6 upperLimitD) noexcept :
            m_data(data),
            m_upperLimitD(upperLimitD)
    {}

    zserio::UInt6 upperLimitD() const
    {
        return m_upperLimitD;
    }
    zserio::UInt3 numberA() const
    {
        return m_data.numberA;
    }
    zserio::UInt16 offsetB() const
    {
        return m_data.offsetB;
    }
    zserio::UInt8 numberB() const
    {
        return m_data.numberB;
    }
    zserio::UInt7 numberC() const
    {
        return m_data.numberC;
    }
    zserio::UInt6 numberD() const
    {
        return m_data.numberD;
    }

    const SimpleParameterizedStructure& zserioData() const
    {
        return m_data;
    }

private:
    const SimpleParameterizedStructure& m_data;
    zserio::UInt6 m_upperLimitD;
};

bool operator==(const View<SimpleParameterizedStructure>& ss1, const View<SimpleParameterizedStructure>& ss2)
{
    return ss1.numberA() == ss2.numberA() && ss1.numberB() == ss2.numberB() && ss1.numberC() == ss2.numberC() &&
            ss1.numberD() == ss2.numberD() && ss1.offsetB() == ss2.offsetB() &&
            ss1.upperLimitD() == ss2.upperLimitD();
}

namespace detail
{

template <>
struct ObjectTraits<SimpleParameterizedStructure>
{
    static void validate(const zserio::View<SimpleParameterizedStructure>& view, std::string_view fieldName)
    {
        (void)fieldName;

        // check constraint
        if (!(view.numberD() <= view.upperLimitD()))
        {
            throw zserio::ConstraintException("validate: Constraint violated!");
        }
    }

    static void write(zserio::BitStreamWriter& writer, const zserio::View<SimpleParameterizedStructure>& view)
    {
        detail::write(writer, view.numberA());
        detail::write(writer, view.offsetB());
        writer.alignTo(8);
        detail::write(writer, view.numberB());
        detail::write(writer, view.numberC());
        detail::write(writer, view.numberD());
    }

    static View<SimpleParameterizedStructure> read(
            zserio::BitStreamReader& reader, SimpleParameterizedStructure& data, zserio::UInt6 upperLimitD)
    {
        View<SimpleParameterizedStructure> view(data, upperLimitD);

        detail::read(reader, data.numberA);
        detail::read(reader, data.offsetB);
        reader.alignTo(8);
        detail::read(reader, data.numberB);
        detail::read(reader, data.numberC);
        detail::read(reader, data.numberD);

        return view;
    }

    static BitSize bitSizeOf(const zserio::View<SimpleParameterizedStructure>& view, BitSize bitPosition)
    {
        BitSize endBitPosition = bitPosition;

        endBitPosition += detail::bitSizeOf(view.numberA());
        endBitPosition += detail::bitSizeOf(view.offsetB());
        endBitPosition = alignTo(8, endBitPosition);
        endBitPosition += detail::bitSizeOf(view.numberB());
        endBitPosition += detail::bitSizeOf(view.numberC());
        endBitPosition += detail::bitSizeOf(view.numberD());

        return endBitPosition - bitPosition;
    }

    static BitSize initializeOffsets(
            const zserio::View<SimpleParameterizedStructure>& view, BitSize bitPosition)
    {
        BitSize endBitPosition = bitPosition;

        endBitPosition += detail::bitSizeOf(view.numberA());
        endBitPosition += detail::bitSizeOf(view.offsetB());
        endBitPosition = alignTo(8, endBitPosition);
        // set offset
        view.zserioData().offsetB = static_cast<uint16_t>(endBitPosition / 8);
        endBitPosition += detail::bitSizeOf(view.numberB());
        endBitPosition += detail::bitSizeOf(view.numberC());
        endBitPosition += detail::bitSizeOf(view.numberD());

        return endBitPosition - bitPosition;
    }
};

} // namespace detail

template <>
class View<PackedArrayStructure>
{
public:
    explicit View(const PackedArrayStructure& data) noexcept :
            m_data(data)
    {}

    ArrayView<const UInt32> values() const
    {
        return ArrayView<const UInt32>(m_data.values);
    }

    const PackedArrayStructure& zserioData() const
    {
        return m_data;
    }

private:
    const PackedArrayStructure& m_data;
};

namespace detail
{

template <>
struct ObjectTraits<PackedArrayStructure>
{
    static void validate(const zserio::View<PackedArrayStructure>&, std::string_view)
    {}

    static void write(zserio::BitStreamWriter& writer, const zserio::View<PackedArrayStructure>& view)
    {
        detail::writePacked<detail::ArrayType::AUTO>(writer, view.values());
    }

    static View<PackedArrayStructure> read(zserio::BitStreamReader& reader, PackedArrayStructure& data)
    {
        View<PackedArrayStructure> view(data);
        detail::readPacked<detail::ArrayType::AUTO>(reader, data.values);
        return view;
    }

    static BitSize bitSizeOf(const zserio::View<PackedArrayStructure>& view, BitSize bitPosition)
    {
        return detail::bitSizeOfPacked<detail::ArrayType::AUTO>(view.values(), bitPosition);
    }
};

} // namespace detail

template <>
class View<ReadLimitsRecorder>
{
public:
    explicit View(const ReadLimitsRecorder& data) noexcept :
            m_data(data)
    {}

    uint64_t memoryLimit() const
    {
        return m_data.memoryLimit;
    }

private:
    const ReadLimitsRecorder& m_data;
};

namespace detail
{

template <>
struct ObjectTraits<ReadLimitsRecorder>
{
    static View<ReadLimitsRecorder> read(zserio::BitStreamReader& reader, ReadLimitsRecorder& data)
    {
        data.memoryLimit = reader.getMemoryLimit();
        return View<ReadLimitsRecorder>(data);
    }
};

} // namespace detail

TEST(SerializeUtilTest, serializeData)
{
    const SimpleStructure simpleStructure{0x07, 0x07, 0x7F};
    const BitBuffer bitBuffer = serialize(simpleStructure);
    ASSERT_EQ(18, bitBuffer.getBitSize());
    ASSERT_EQ(0xE0, bitBuffer.getData()[0]);
    ASSERT_EQ(0xFF, bitBuffer.getData()[1]);
    ASSERT_EQ(0xC0, bitBuffer.getData()[2]);
}

TEST(SerializeUtilTest, serializeDataToBytes)
{
    const SimpleStructure simpleStructure{0x07, 0x07, 0x7F};
    const Vector<uint8_t> buffer = serializeToBytes(simpleStructure);
    ASSERT_EQ(3, buffer.size());
    ASSERT_EQ(0xE0, buffer.at(0));
    ASSERT_EQ(0xFF, buffer.at(1));
    ASSERT_EQ(0xC0, buffer.at(2));
}

TEST(SerializeUtilTest, serializeDataWithAllocator)
{
    const TrackingAllocator<uint8_t> allocator;
    const SimpleStructure simpleStructure{0x07, 0x07, 0x7F};
    const BasicBitBuffer<TrackingAllocator<uint8_t>> bitBuffer = serialize(simpleStructure, allocator);
    ASSERT_EQ(1, allocator.numAllocs());
    ASSERT_EQ(3, allocator.totalAllocatedSize());
    ASSERT_EQ(18, bitBuffer.getBitSize());
    ASSERT_EQ(0xE0, bitBuffer.getData()[0]);
    ASSERT_EQ(0xFF, bitBuffer.getData()[1]);
    ASSERT_EQ(0xC0, bitBuffer.getData()[2]);
}

TEST(SerializeUtilTest, serializeDataToBytesWithAllocator)
{
    const TrackingAllocator<uint8_t> allocator;
    const SimpleStructure simpleStructure{0x07, 0x07, 0x7F};
    const Vector<uint8_t, TrackingAllocator<uint8_t>> buffer = serializeToBytes(simpleStructure, allocator);
    ASSERT_EQ(1, allocator.numAllocs());
    ASSERT_EQ(3, allocator.totalAllocatedSize());
    ASSERT_EQ(3, buffer.size());
    ASSERT_EQ(0xE0, buffer.at(0));
    ASSERT_EQ(0xFF, buffer.at(1));
    ASSERT_EQ(0xC0, buffer.at(2));
}

TEST(SerializeUtilTest, serializeView)
{
    const SimpleStructure simpleStructure{0x07, 0x07, 0x7F};
    const View<SimpleStructure> view(simpleStructure);
    const BitBuffer bitBuffer = serialize(view);
    ASSERT_EQ(18, bitBuffer.getBitSize());
    ASSERT_EQ(0xE0, bitBuffer.getData()[0]);
    ASSERT_EQ(0xFF, bitBuffer.getData()[1]);
    ASSERT_EQ(0xC0, bitBuffer.getData()[2]);
}

TEST(SerializeUtilTest, serializeViewToBytes)
{
    const SimpleStructure simpleStructure{0x07, 0x07, 0x7F};
    const View<SimpleStructure> view(simpleStructure);
    const Vector<uint8_t> buffer = serializeToBytes(view);
    ASSERT_EQ(3, buffer.size());
    ASSERT_EQ(0xE0, buffer.at(0));
    ASSERT_EQ(0xFF, buffer.at(1));
    ASSERT_EQ(0xC0, buffer.at(2));
}

TEST(SerializeUtilTest, serializeViewWithAllocator)
{
    const TrackingAllocator<uint8_t> allocator;
    const SimpleStructure simpleStructure{0x07, 0x07, 0x7F};
    const View<SimpleStructure> view(simpleStructure);
    const BasicBitBuffer<TrackingAllocator<uint8_t>> bitBuffer = serialize(view, allocator);

    ASSERT_EQ(1, allocator.numAllocs());
    ASSERT_EQ(3, allocator.totalAllocatedSize());
    ASSERT_EQ(18, bitBuffer.getBitSize());
    ASSERT_EQ(0xE0, bitBuffer.getData()[0]);
    ASSERT_EQ(0xFF, bitBuffer.getData()[1]);
    ASSERT_EQ(0xC0, bitBuffer.getData()[2]);
}

TEST(SerializeUtilTest, serializeViewToBytesWithAllocator)
{
    const TrackingAllocator<uint8_t> allocator;
    const SimpleStructure simpleStructure{0x07, 0x07, 0x7F};
    const View<SimpleStructure> view(simpleStructure);
    const Vector<uint8_t, TrackingAllocator<uint8_t>> buffer = serializeToBytes(view, allocator);

    ASSERT_EQ(1, allocator.numAllocs());
    ASSERT_EQ(3, allocator.totalAllocatedSize());
    ASSERT_EQ(3, buffer.size());
    ASSERT_EQ(0xE0, buffer.at(0));
    ASSERT_EQ(0xFF, buffer.at(1));
    ASSERT_EQ(0xC0, buffer.at(2));
}

TEST(SerializeUtilTest, serializeDataView)
{
    const SimpleStructure simpleStructure{0x07, 0x07, 0x7F};
    const DataView<SimpleStructure> dataView(simpleStructure);
    const BitBuffer bitBuffer = serialize(dataView);
    ASSERT_EQ(18, bitBuffer.getBitSize());
    ASSERT_EQ(0xE0, bitBuffer.getData()[0]);
    ASSERT_EQ(0xFF, bitBuffer.getData()[1]);
    ASSERT_EQ(0xC0, bitBuffer.getData()[2]);
}

TEST(SerializeUtilTest, serializeDataViewToBytes)
{
    const SimpleStructure simpleStructure{0x07, 0x07, 0x7F};
    const DataView<SimpleStructure> dataView(simpleStructure);
    const Vector<uint8_t> buffer = serializeToBytes(dataView);
    ASSERT_EQ(3, buffer.size());
    ASSERT_EQ(0xE0, buffer.at(0));
    ASSERT_EQ(0xFF, buffer.at(1));
    ASSERT_EQ(0xC0, buffer.at(2));
}

TEST(SerializeUtilTest, serializeDataViewWithAllocator)
{
    const TrackingAllocator<uint8_t> allocator;
    const SimpleStructure simpleStructure{0x07, 0x07, 0x7F};
    const DataView<SimpleStructure> dataView(simpleStructure);
    const BasicBitBuffer<TrackingAllocator<uint8_t>> bitBuffer = serialize(dataView, allocator);

    ASSERT_EQ(1, allocator.numAllocs());
    ASSERT_EQ(3, allocator.totalAllocatedSize());
    ASSERT_EQ(18, bitBuffer.getBitSize());
    ASSERT_EQ(0xE0, bitBuffer.getData()[0]);
    ASSERT_EQ(0xFF, bitBuffer.getData()[1]);
    ASSERT_EQ(0xC0, bitBuffer.getData()[2]);
}

TEST(SerializeUtilTest, serializeDataViewToBytesWithAllocator)
{
    const TrackingAllocator<uint8_t> allocator;
    const SimpleStructure simpleStructure{0x07, 0x07, 0x7F};
    const DataView<SimpleStructure> dataView(simpleStructure);
    const Vector<uint8_t, TrackingAllocator<uint8_t>> buffer = serializeToBytes(dataView, allocator);

    ASSERT_EQ(1, allocator.numAllocs());
    ASSERT_EQ(3, allocator.totalAllocatedSize());
    ASSERT_EQ(3, buffer.size());
    ASSERT_EQ(0xE0, buffer.at(0));
    ASSERT_EQ(0xFF, buffer.at(1));
    ASSERT_EQ(0xC0, buffer.at(2));
}

TEST(SerializeUtilTest, deserializeData)
{
    const std::array<uint8_t, 3> buffer = {0xE0, 0xFF, 0xC0};
    const BitBuffer bitBuffer(buffer, 18);
    SimpleStructure simpleStructure;
    const View<SimpleStructure> view = deserialize(bitBuffer, simpleStructure);
    ASSERT_EQ(0x07, simpleStructure.numberA);
    ASSERT_EQ(0x07, simpleStructure.numberB);
    ASSERT_EQ(0x7F, simpleStructure.numberC);
    ASSERT_EQ(simpleStructure.numberA, view.numberA());
    ASSERT_EQ(simpleStructure.numberB, view.numberB());
    ASSERT_EQ(simpleStructure.numberC, view.numberC());

    SimpleStructure simpleStructure2;
    const View<SimpleStructure> view2 = deserialize(bitBuffer, ArrayPreallocation(1024), simpleStructure2);
    ASSERT_EQ(view2, view);
}

TEST(SerializeUtilTest, deserializeDataFromBytes)
{
    const std::array<uint8_t, 3> buffer = {0xE0, 0xFF, 0xC0};
    Span<const uint8_t> byteBuffer(buffer);
    SimpleStructure simpleStructure;
    const View<SimpleStructure> view = deserializeFromBytes(byteBuffer, simpleStructure);
    ASSERT_EQ(0x07, simpleStructure.numberA);
    ASSERT_EQ(0x07, simpleStructure.numberB);
    ASSERT_EQ(0x7F, simpleStructure.numberC);
    ASSERT_EQ(simpleStructure.numberA, view.numberA());
    ASSERT_EQ(simpleStructure.numberB, view.numberB());
    ASSERT_EQ(simpleStructure.numberC, view.numberC());

    SimpleStructure simpleStructure2;
    const View<SimpleStructure> view2 =
            deserializeFromBytes(byteBuffer, ArrayPreallocation(1024), simpleStructure2);
    ASSERT_EQ(view2, view);
}

TEST(SerializeUtilTest, deserializeDataView)
{
    const std::array<uint8_t, 3> buffer = {0xE0, 0xFF, 0xC0};
    const BitBuffer bitBuffer(buffer, 18);
    const DataView<SimpleStructure> dataView = deserialize<SimpleStructure>(bitBuffer);
    ASSERT_EQ(0x07, dataView.numberA());
    ASSERT_EQ(0x07, dataView.numberB());
    ASSERT_EQ(0x7F, dataView.numberC());

    const DataView<SimpleStructure> dataView2 =
            deserialize<SimpleStructure>(bitBuffer, ArrayPreallocation(1024));
    ASSERT_EQ(dataView2, dataView);
}

TEST(SerializeUtilTest, deserializeDataViewFromBytes)
{
    const std::array<uint8_t, 3> buffer = {0xE0, 0xFF, 0xC0};
    Span<const uint8_t> byteBuffer(buffer);
    const DataView<SimpleStructure> dataView = deserializeFromBytes<SimpleStructure>(byteBuffer);
    ASSERT_EQ(0x07, dataView.numberA());
    ASSERT_EQ(0x07, dataView.numberB());
    ASSERT_EQ(0x7F, dataView.numberC());

    const DataView<SimpleStructure> dataView2 =
            deserializeFromBytes<SimpleStructure>(byteBuffer, ArrayPreallocation(1024));
    ASSERT_EQ(dataView2, dataView);
}

TEST(SerializeUtilTest, serializeDataToFile)
{
    const SimpleStructure simpleStructure{0x07, 0x07, 0x7F};
    std::string_view fileName("SerializationTest.bin");
    serializeToFile(simpleStructure, fileName);

    std::ifstream file(fileName.data(), std::ios::binary);
    const std::vector<uint8_t> readData(
            (std::istreambuf_iterator<char>(file)), (std::istreambuf_iterator<char>()));
    ASSERT_EQ(3, readData.size());
    ASSERT_EQ(0xE0, readData[0]);
    ASSERT_EQ(0xFF, readData[1]);
    ASSERT_EQ(0xC0, readData[2]);
}

TEST(SerializeUtilTest, serializeViewToFile)
{
    const SimpleStructure simpleStructure{0x07, 0x07, 0x7F};
    std::string_view fileName("SerializeViewToFile.bin");
    const View<SimpleStructure> view(simpleStructure);
    serializeToFile(view, fileName);

    std::ifstream file(fileName.data(), std::ios::binary);
    const std::vector<uint8_t> readData(
            (std::istreambuf_iterator<char>(file)), (std::istreambuf_iterator<char>()));
    file.close();
    ASSERT_EQ(3, readData.size());
    ASSERT_EQ(0xE0, readData[0]);
    ASSERT_EQ(0xFF, readData[1]);
    ASSERT_EQ(0xC0, readData[2]);
}

TEST(SerializeUtilTest, serializeDataViewToFile)
{
    const SimpleStructure simpleStructure{0x07, 0x07, 0x7F};
    std::string_view fileName("SerializeViewToFile.bin");
    const DataView<SimpleStructure> dataView(simpleStructure);
    serializeToFile(dataView, fileName);

    std::ifstream file(fileName.data(), std::ios::binary);
    const std::vector<uint8_t> readData(
            (std::istreambuf_iterator<char>(file)), (std::istreambuf_iterator<char>()));
    file.close();
    ASSERT_EQ(3, readData.size());
    ASSERT_EQ(0xE0, readData[0]);
    ASSERT_EQ(0xFF, readData[1]);
    ASSERT_EQ(0xC0, readData[2]);
}

TEST(SerializeUtilTest, deserializeDataFromFile)
{
    std::string_view fileName("DeserializeDataFromFile.bin");
    const std::vector<char> data({static_cast<char>(0xE0), static_cast<char>(0xFF), static_cast<char>(0xC0)});
    std::ofstream file;
    file.open(fileName.data(), std::ios::out | std::ios::binary);
    file.write(&data[0], static_cast<std::streamsize>(data.size()));
    file.close();

    SimpleStructure simpleStructure;
    const View<SimpleStructure> view = deserializeFromFile(fileName, simpleStructure);
    ASSERT_EQ(0x07, simpleStructure.numberA);
    ASSERT_EQ(0x07, simpleStructure.numberB);
    ASSERT_EQ(0x7F, simpleStructure.numberC);
    ASSERT_EQ(simpleStructure.numberA, view.numberA());
    ASSERT_EQ(simpleStructure.numberB, view.numberB());
    ASSERT_EQ(simpleStructure.numberC, view.numberC());

    SimpleStructure simpleStructure2;
    const View<SimpleStructure> view2 =
            deserializeFromFile(fileName, ArrayPreallocation(1024), simpleStructure2);
    ASSERT_EQ(view2, view);
}

TEST(SerializeUtilTest, deserializeDataViewFromFile)
{
    std::string_view fileName("DeserializeDataFromFile.bin");
    const std::vector<char> data({static_cast<char>(0xE0), static_cast<char>(0xFF), static_cast<char>(0xC0)});
    std::ofstream file;
    file.open(fileName.data(), std::ios::out | std::ios::binary);
    file.write(&data[0], static_cast<std::streamsize>(data.size()));
    file.close();

    const DataView<SimpleStructure> dataView = deserializeFromFile<SimpleStructure>(fileName);
    ASSERT_EQ(0x07, dataView.numberA());
    ASSERT_EQ(0x07, dataView.numberB());
    ASSERT_EQ(0x7F, dataView.numberC());

    const DataView<SimpleStructure> dataView2 =
            deserializeFromFile<SimpleStructure>(fileName, ArrayPreallocation(1024));
    ASSERT_EQ(dataView2, dataView);
}

TEST(SerializeUtilTest, serializeParameterizedData)
{
    const SimpleParameterizedStructure simpleParameterizedStructure{0x07, 0x07, 0x7F, 0x01};
    EXPECT_EQ(45, detail::bitSizeOf(View(simpleParameterizedStructure, static_cast<UInt6>(0x0F))));
    const BitBuffer bitBuffer = serialize(simpleParameterizedStructure, static_cast<UInt6>(0x0F));
    ASSERT_EQ(45, bitBuffer.getBitSize());
    EXPECT_EQ(3, simpleParameterizedStructure.offsetB);
    ASSERT_EQ(0xE0, bitBuffer.getData()[0]);
    ASSERT_EQ(0x00, bitBuffer.getData()[1]);
    ASSERT_EQ(0x60, bitBuffer.getData()[2]);
    ASSERT_EQ(0x07, bitBuffer.getData()[3]);
    ASSERT_EQ(0xFE, bitBuffer.getData()[4]);
    ASSERT_EQ(0x08, bitBuffer.getData()[5]);
}

TEST(SerializeUtilTest, deserializeParameterizedData)
{
    const std::array<uint8_t, 6> buffer = {0xE0, 0x00, 0x60, 0x07, 0xFE, 0x08};
    const BitBuffer bitBuffer(buffer, 45);
    SimpleParameterizedStructure simpleParameterizedStructure;
    const UInt6 upperLimitD = 0x0F;
    const View<SimpleParameterizedStructure> view =
            deserialize(bitBuffer, simpleParameterizedStructure, upperLimitD);

    ASSERT_EQ(0x07, simpleParameterizedStructure.numberA);
    ASSERT_EQ(3, simpleParameterizedStructure.offsetB);
    ASSERT_EQ(0x07, simpleParameterizedStructure.numberB);
    ASSERT_EQ(0x7F, simpleParameterizedStructure.numberC);
    ASSERT_EQ(0x01, simpleParameterizedStructure.numberD);
    ASSERT_EQ(0x0F, view.upperLimitD());
    ASSERT_EQ(simpleParameterizedStructure.numberA, view.numberA());
    ASSERT_EQ(simpleParameterizedStructure.offsetB, view.offsetB());
    ASSERT_EQ(simpleParameterizedStructure.numberB, view.numberB());
    ASSERT_EQ(simpleParameterizedStructure.numberC, view.numberC());
    ASSERT_EQ(simpleParameterizedStructure.numberD, view.numberD());

    SimpleParameterizedStructure simpleParameterizedStructure2;
    const View<SimpleParameterizedStructure> view2 = deserialize<SimpleParameterizedStructure>(
            bitBuffer, ArrayPreallocation(1024), simpleParameterizedStructure2, upperLimitD);
    ASSERT_EQ(view2, view);
}

TEST(SerializeUtilTest, deserializeParameterizedDataWithReadLimits)
{
    const std::array<uint8_t, 6> buffer = {0xE0, 0x00, 0x60, 0x07, 0xFE, 0x08};
    const BitBuffer bitBuffer(buffer, 45);
    const UInt6 upperLimitD = 0x0F;
    ReadLimits readLimits;
    readLimits.setMemoryLimit(1);

    SimpleParameterizedStructure simpleParameterizedStructure;
    const View<SimpleParameterizedStructure> view =
            deserialize(bitBuffer, readLimits, simpleParameterizedStructure, upperLimitD);
    ASSERT_EQ(0x07, simpleParameterizedStructure.numberA);
    ASSERT_EQ(0x01, simpleParameterizedStructure.numberD);
    ASSERT_EQ(0x0F, view.upperLimitD());

    SimpleParameterizedStructure simpleParameterizedStructure2;
    const View<SimpleParameterizedStructure> view2 = deserialize(
            bitBuffer, ArrayPreallocation(1024), readLimits, simpleParameterizedStructure2, upperLimitD);
    ASSERT_EQ(view2, view);

    const DataView<SimpleParameterizedStructure> dataView =
            deserialize<SimpleParameterizedStructure>(bitBuffer, readLimits, upperLimitD);
    ASSERT_EQ(dataView, view);

    const DataView<SimpleParameterizedStructure> dataView2 = deserialize<SimpleParameterizedStructure>(
            bitBuffer, ArrayPreallocation(1024), readLimits, upperLimitD);
    ASSERT_EQ(dataView2, view);
}

class SerializeUtilReadLimitsTest : public ::testing::Test
{
protected:
    SerializeUtilReadLimitsTest() :
            m_values{100, 101, 102, 103, 104, 105, 106, 107, 108, 109},
            m_bitBuffer(serialize(PackedArrayStructure(m_values))),
            m_bytes(serializeToBytes(PackedArrayStructure(m_values))),
            m_enough(),
            m_tooSmall()
    {
        const uint64_t neededMemory = m_values.size() * sizeof(UInt32);
        m_enough.setMemoryLimit(neededMemory);
        m_tooSmall.setMemoryLimit(neededMemory - 1);
    }

    static void assertMemoryLimitExceeded(const std::function<void()>& deserializeFunc)
    {
        try
        {
            deserializeFunc();
            FAIL() << "Expected CppRuntimeException!";
        }
        catch (const CppRuntimeException& exception)
        {
            ASSERT_STREQ("BitStreamReader: Memory limit exceeded while reading an array!", exception.what());
        }
    }

    const Vector<UInt32> m_values;
    const BitBuffer m_bitBuffer;
    const Vector<uint8_t> m_bytes;
    ReadLimits m_enough;
    ReadLimits m_tooSmall;
};

TEST_F(SerializeUtilReadLimitsTest, deserializeData)
{
    PackedArrayStructure data;
    (void)deserialize(m_bitBuffer, data);
    ASSERT_EQ(m_values, data.values);

    PackedArrayStructure data1;
    (void)deserialize(m_bitBuffer, m_enough, data1);
    ASSERT_EQ(m_values, data1.values);

    PackedArrayStructure data2;
    const ReadLimits& constEnough = m_enough;
    (void)deserialize(m_bitBuffer, constEnough, data2);
    ASSERT_EQ(m_values, data2.values);

    PackedArrayStructure data3;
    (void)deserialize(m_bitBuffer, ReadLimits(), data3);
    ASSERT_EQ(m_values, data3.values);

    PackedArrayStructure data4;
    (void)deserialize(m_bitBuffer, ArrayPreallocation(1024), m_enough, data4);
    ASSERT_EQ(m_values, data4.values);

    PackedArrayStructure data5;
    ArrayPreallocation arrayPreallocation(1024);
    (void)deserialize(m_bitBuffer, arrayPreallocation, m_enough, data5);
    ASSERT_EQ(m_values, data5.values);

    PackedArrayStructure data6;
    assertMemoryLimitExceeded([&]() {
        (void)deserialize(m_bitBuffer, m_tooSmall, data6);
    });
    assertMemoryLimitExceeded([&]() {
        (void)deserialize(m_bitBuffer, ArrayPreallocation(1024), m_tooSmall, data6);
    });
}

TEST_F(SerializeUtilReadLimitsTest, deserializeDataFromBytes)
{
    PackedArrayStructure data;
    (void)deserializeFromBytes(m_bytes, data);
    ASSERT_EQ(m_values, data.values);

    PackedArrayStructure data1;
    (void)deserializeFromBytes(m_bytes, m_enough, data1);
    ASSERT_EQ(m_values, data1.values);

    PackedArrayStructure data2;
    const ReadLimits& constEnough = m_enough;
    (void)deserializeFromBytes(m_bytes, constEnough, data2);
    ASSERT_EQ(m_values, data2.values);

    PackedArrayStructure data3;
    (void)deserializeFromBytes(m_bytes, ArrayPreallocation(1024), m_enough, data3);
    ASSERT_EQ(m_values, data3.values);

    PackedArrayStructure data4;
    assertMemoryLimitExceeded([&]() {
        (void)deserializeFromBytes(m_bytes, m_tooSmall, data4);
    });
    assertMemoryLimitExceeded([&]() {
        (void)deserializeFromBytes(m_bytes, ArrayPreallocation(1024), m_tooSmall, data4);
    });
}

TEST_F(SerializeUtilReadLimitsTest, deserializeDataView)
{
    const DataView<PackedArrayStructure> dataView = deserialize<PackedArrayStructure>(m_bitBuffer);
    ASSERT_EQ(m_values, dataView.zserioData().values);

    const DataView<PackedArrayStructure> dataView1 = deserialize<PackedArrayStructure>(m_bitBuffer, m_enough);
    ASSERT_EQ(m_values, dataView1.zserioData().values);

    const ReadLimits& constEnough = m_enough;
    const DataView<PackedArrayStructure> dataView2 =
            deserialize<PackedArrayStructure>(m_bitBuffer, constEnough);
    ASSERT_EQ(m_values, dataView2.zserioData().values);

    const DataView<PackedArrayStructure> dataView3 =
            deserialize<PackedArrayStructure>(m_bitBuffer, ArrayPreallocation(1024), m_enough);
    ASSERT_EQ(m_values, dataView3.zserioData().values);

    const PackedArrayStructure::allocator_type allocator;
    const DataView<PackedArrayStructure> dataView4 =
            deserialize<PackedArrayStructure>(m_bitBuffer, m_enough, allocator);
    ASSERT_EQ(m_values, dataView4.zserioData().values);

    const DataView<PackedArrayStructure> dataView5 =
            deserialize<PackedArrayStructure>(m_bitBuffer, ArrayPreallocation(1024), m_enough, allocator);
    ASSERT_EQ(m_values, dataView5.zserioData().values);

    assertMemoryLimitExceeded([&]() {
        (void)deserialize<PackedArrayStructure>(m_bitBuffer, m_tooSmall);
    });
    assertMemoryLimitExceeded([&]() {
        (void)deserialize<PackedArrayStructure>(m_bitBuffer, ArrayPreallocation(1024), m_tooSmall);
    });
    assertMemoryLimitExceeded([&]() {
        (void)deserialize<PackedArrayStructure>(m_bitBuffer, m_tooSmall, allocator);
    });
    assertMemoryLimitExceeded([&]() {
        (void)deserialize<PackedArrayStructure>(m_bitBuffer, ArrayPreallocation(1024), m_tooSmall, allocator);
    });
}

TEST_F(SerializeUtilReadLimitsTest, deserializeDataViewFromBytes)
{
    const DataView<PackedArrayStructure> dataView = deserializeFromBytes<PackedArrayStructure>(m_bytes);
    ASSERT_EQ(m_values, dataView.zserioData().values);

    const DataView<PackedArrayStructure> dataView1 =
            deserializeFromBytes<PackedArrayStructure>(m_bytes, m_enough);
    ASSERT_EQ(m_values, dataView1.zserioData().values);

    const DataView<PackedArrayStructure> dataView2 =
            deserializeFromBytes<PackedArrayStructure>(m_bytes, ArrayPreallocation(1024), m_enough);
    ASSERT_EQ(m_values, dataView2.zserioData().values);

    const PackedArrayStructure::allocator_type allocator;
    const DataView<PackedArrayStructure> dataView3 =
            deserializeFromBytes<PackedArrayStructure>(m_bytes, m_enough, allocator);
    ASSERT_EQ(m_values, dataView3.zserioData().values);

    const DataView<PackedArrayStructure> dataView4 =
            deserializeFromBytes<PackedArrayStructure>(m_bytes, ArrayPreallocation(1024), m_enough, allocator);
    ASSERT_EQ(m_values, dataView4.zserioData().values);

    assertMemoryLimitExceeded([&]() {
        (void)deserializeFromBytes<PackedArrayStructure>(m_bytes, m_tooSmall);
    });
    assertMemoryLimitExceeded([&]() {
        (void)deserializeFromBytes<PackedArrayStructure>(m_bytes, ArrayPreallocation(1024), m_tooSmall);
    });
    assertMemoryLimitExceeded([&]() {
        (void)deserializeFromBytes<PackedArrayStructure>(m_bytes, m_tooSmall, allocator);
    });
    assertMemoryLimitExceeded([&]() {
        (void)deserializeFromBytes<PackedArrayStructure>(
                m_bytes, ArrayPreallocation(1024), m_tooSmall, allocator);
    });
}

TEST_F(SerializeUtilReadLimitsTest, deserializeFromFile)
{
    std::string_view fileName("SerializeUtilReadLimitsTest.bin");
    serializeToFile(PackedArrayStructure(m_values), fileName);

    PackedArrayStructure data1;
    (void)deserializeFromFile(fileName, m_enough, data1);
    ASSERT_EQ(m_values, data1.values);

    PackedArrayStructure data2;
    (void)deserializeFromFile(fileName, ArrayPreallocation(1024), m_enough, data2);
    ASSERT_EQ(m_values, data2.values);

    const DataView<PackedArrayStructure> dataView1 = deserializeFromFile<PackedArrayStructure>(fileName);
    ASSERT_EQ(m_values, dataView1.zserioData().values);

    const DataView<PackedArrayStructure> dataView2 =
            deserializeFromFile<PackedArrayStructure>(fileName, m_enough);
    ASSERT_EQ(m_values, dataView2.zserioData().values);

    const DataView<PackedArrayStructure> dataView3 =
            deserializeFromFile<PackedArrayStructure>(fileName, ArrayPreallocation(1024), m_enough);
    ASSERT_EQ(m_values, dataView3.zserioData().values);

    const DataView<PackedArrayStructure> dataView4 =
            deserializeFromFile<PackedArrayStructure>(fileName, ArrayPreallocation(1024));
    ASSERT_EQ(m_values, dataView4.zserioData().values);

    PackedArrayStructure data3;
    assertMemoryLimitExceeded([&]() {
        (void)deserializeFromFile(fileName, m_tooSmall, data3);
    });
    assertMemoryLimitExceeded([&]() {
        (void)deserializeFromFile(fileName, ArrayPreallocation(1024), m_tooSmall, data3);
    });
    assertMemoryLimitExceeded([&]() {
        (void)deserializeFromFile<PackedArrayStructure>(fileName, m_tooSmall);
    });
    assertMemoryLimitExceeded([&]() {
        (void)deserializeFromFile<PackedArrayStructure>(fileName, ArrayPreallocation(1024), m_tooSmall);
    });
}

TEST(SerializeUtilTest, readLimitsReachReader)
{
    ReadLimits readLimits;
    readLimits.setMemoryLimit(12345);
    const std::array<uint8_t, 4> buffer = {0x01, 0x02, 0x03, 0x04};
    const uint64_t defaultLimit = ReadLimits().getMemoryLimit(buffer.size());
    const ArrayPreallocation arrayPreallocation(1024);
    const ReadLimitsRecorder::allocator_type allocator;

    const BitBuffer bitBuffer(Span<const uint8_t>(buffer), buffer.size() * 8);
    ReadLimitsRecorder data;
    ASSERT_EQ(12345, deserialize(bitBuffer, readLimits, data).memoryLimit());
    ASSERT_EQ(12345, deserialize(bitBuffer, arrayPreallocation, readLimits, data).memoryLimit());
    ASSERT_EQ(defaultLimit, deserialize(bitBuffer, data).memoryLimit());
    ASSERT_EQ(defaultLimit, deserialize(bitBuffer, arrayPreallocation, data).memoryLimit());
    ASSERT_EQ(12345, deserialize<ReadLimitsRecorder>(bitBuffer, readLimits).memoryLimit());
    ASSERT_EQ(12345, deserialize<ReadLimitsRecorder>(bitBuffer, arrayPreallocation, readLimits).memoryLimit());
    ASSERT_EQ(12345, deserialize<ReadLimitsRecorder>(bitBuffer, readLimits, allocator).memoryLimit());
    ASSERT_EQ(12345,
            deserialize<ReadLimitsRecorder>(bitBuffer, arrayPreallocation, readLimits, allocator)
                    .memoryLimit());
    ASSERT_EQ(defaultLimit, deserialize<ReadLimitsRecorder>(bitBuffer).memoryLimit());
    ASSERT_EQ(defaultLimit, deserialize<ReadLimitsRecorder>(bitBuffer, allocator).memoryLimit());

    const Span<const uint8_t> bytes(buffer);
    ASSERT_EQ(12345, deserializeFromBytes(bytes, readLimits, data).memoryLimit());
    ASSERT_EQ(12345, deserializeFromBytes(bytes, arrayPreallocation, readLimits, data).memoryLimit());
    ASSERT_EQ(defaultLimit, deserializeFromBytes(bytes, data).memoryLimit());
    ASSERT_EQ(12345, deserializeFromBytes<ReadLimitsRecorder>(bytes, readLimits).memoryLimit());
    ASSERT_EQ(12345,
            deserializeFromBytes<ReadLimitsRecorder>(bytes, arrayPreallocation, readLimits).memoryLimit());
    ASSERT_EQ(12345, deserializeFromBytes<ReadLimitsRecorder>(bytes, readLimits, allocator).memoryLimit());
    ASSERT_EQ(12345,
            deserializeFromBytes<ReadLimitsRecorder>(bytes, arrayPreallocation, readLimits, allocator)
                    .memoryLimit());
    ASSERT_EQ(defaultLimit, deserializeFromBytes<ReadLimitsRecorder>(bytes).memoryLimit());

    std::string_view fileName("SerializeUtilReadLimitsReachReaderTest.bin");
    writeBufferToFile(bitBuffer, fileName);
    ASSERT_EQ(12345, deserializeFromFile(fileName, readLimits, data).memoryLimit());
    ASSERT_EQ(12345, deserializeFromFile(fileName, arrayPreallocation, readLimits, data).memoryLimit());
    ASSERT_EQ(defaultLimit, deserializeFromFile(fileName, data).memoryLimit());
    ASSERT_EQ(12345, deserializeFromFile<ReadLimitsRecorder>(fileName, readLimits).memoryLimit());
    ASSERT_EQ(12345,
            deserializeFromFile<ReadLimitsRecorder>(fileName, arrayPreallocation, readLimits).memoryLimit());
    ASSERT_EQ(defaultLimit, deserializeFromFile<ReadLimitsRecorder>(fileName).memoryLimit());
}

} // namespace zserio
