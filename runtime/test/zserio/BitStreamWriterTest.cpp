#include <array>
#include <cstring>
#include <limits>

#include "gtest/gtest.h"
#include "zserio/BitStreamWriter.h"
#include "zserio/CppRuntimeException.h"

namespace zserio
{

class BitStreamWriterTest : public testing::Test
{
public:
    BitStreamWriterTest() :
            m_externalBuffer(),
            m_externalBufferWriter(m_externalBuffer.data(), m_externalBuffer.size()),
            m_dummyBufferWriter(nullptr, 0)
    {
        m_externalBuffer.fill(0);
    }

protected:
    std::array<uint8_t, 512> m_externalBuffer;
    BitStreamWriter m_externalBufferWriter;
    BitStreamWriter m_dummyBufferWriter;
};

TEST_F(BitStreamWriterTest, rawConstructor)
{
    std::array<uint8_t, 2> data = {0x00, 0x00};
    BitStreamWriter writer(data.data(), data.size());

    ASSERT_EQ(data.data(), writer.getBuffer().data());
    ASSERT_EQ(data.size() * 8, writer.getBufferBitSize());

    writer.writeUnsignedBits32(0x1F, 5);
    writer.writeUnsignedBits32(0x07, 3);
    ASSERT_EQ(0xFF, writer.getBuffer()[0]);
    ASSERT_THROW(writer.writeUnsignedBits32(0xFFFF, 16), CppRuntimeException);
    writer.writeUnsignedBits32(0x07, 3);
    writer.writeUnsignedBits32(0x00, 5);
    ASSERT_EQ(0xE0, writer.getBuffer()[1]);
}

TEST_F(BitStreamWriterTest, rawConstructorWithBitSize)
{
    std::array<uint8_t, 2> data = {0x00, 0x00};
    BitStreamWriter writer(data.data(), 15, BitsTag());

    ASSERT_EQ(data.data(), writer.getBuffer().data());
    ASSERT_EQ(15, writer.getBufferBitSize());

    writer.writeUnsignedBits32(0x1F, 5);
    writer.writeUnsignedBits32(0x07, 3);
    ASSERT_EQ(0xFF, writer.getBuffer()[0]);
    ASSERT_THROW(writer.writeUnsignedBits32(0xFF, 8), CppRuntimeException);
    writer.writeUnsignedBits32(0x07, 3);
    writer.writeUnsignedBits32(0x00, 4);
    ASSERT_EQ(0xE0, writer.getBuffer()[1]);
}

TEST_F(BitStreamWriterTest, spanConstructor)
{
    std::array<uint8_t, 2> data = {0x00, 0x00};
    const Span<uint8_t> span(data);
    BitStreamWriter writer(span);

    ASSERT_EQ(span.data(), writer.getBuffer().data());
    ASSERT_EQ(span.size() * 8, writer.getBufferBitSize());

    writer.writeUnsignedBits32(0x1F, 5);
    writer.writeUnsignedBits32(0x07, 3);
    ASSERT_EQ(0xFF, writer.getBuffer()[0]);
    ASSERT_THROW(writer.writeUnsignedBits32(0xFFFF, 16), CppRuntimeException);
    writer.writeUnsignedBits32(0x07, 3);
    writer.writeUnsignedBits32(0x00, 5);
    ASSERT_EQ(0xE0, writer.getBuffer()[1]);
}

TEST_F(BitStreamWriterTest, spanConstructorWithBitSize)
{
    std::array<uint8_t, 2> data = {0x00, 0x00};
    const Span<uint8_t> span(data);
    BitStreamWriter writer(span, 15);
    ASSERT_THROW(BitStreamWriter wrongWriter(span, 17), CppRuntimeException);

    ASSERT_EQ(span.data(), writer.getBuffer().data());
    ASSERT_EQ(15, writer.getBufferBitSize());

    writer.writeUnsignedBits32(0x1F, 5);
    writer.writeUnsignedBits32(0x07, 3);
    ASSERT_EQ(0xFF, writer.getBuffer()[0]);
    ASSERT_THROW(writer.writeUnsignedBits32(0xFF, 8), CppRuntimeException);
    writer.writeUnsignedBits32(0x07, 3);
    writer.writeUnsignedBits32(0x00, 4);
    ASSERT_EQ(0xE0, writer.getBuffer()[1]);
}

TEST_F(BitStreamWriterTest, bitBufferConstructor)
{
    BitBuffer bitBuffer(11);
    BitStreamWriter writer(bitBuffer);

    ASSERT_EQ(bitBuffer.getBuffer(), writer.getBuffer().data());
    ASSERT_EQ(bitBuffer.getBitSize(), writer.getBufferBitSize());

    writer.writeUnsignedBits32(0x1F, 5);
    writer.writeUnsignedBits32(0x07, 3);
    ASSERT_EQ(0xFF, writer.getBuffer()[0]);
    ASSERT_THROW(writer.writeUnsignedBits32(0x0F, 4), CppRuntimeException);
    writer.writeUnsignedBits32(0x07, 3);
    ASSERT_EQ(0xE0, writer.getBuffer()[1]);
}

TEST_F(BitStreamWriterTest, writeUnalignedData)
{
    // number expected to be written at offset
    const uint8_t testValue = 123;

    for (uint8_t offset = 0; offset <= 64; ++offset)
    {
        BitBuffer bitBuffer(8U + offset);
        // fill the buffer with 1s to check proper masking
        std::memset(bitBuffer.getBuffer(), 0xFF, bitBuffer.getByteSize());

        BitStreamWriter writer(bitBuffer);

        if (offset > 0)
        {
            writer.writeUnsignedBits64(0, offset);
        }
        writer.writeUnsignedBits32(testValue, 8);

        // check eof
        ASSERT_THROW(writer.writeUnsignedBits64(0, 1), CppRuntimeException);

        // check written value
        uint8_t writtenTestValue = static_cast<uint8_t>(bitBuffer.getData()[offset / 8U] << (offset % 8U));
        if (offset % 8 != 0)
        {
            const uint8_t val =
                    static_cast<uint8_t>(bitBuffer.getData()[offset / 8U + 1U] >> (8U - (offset % 8U)));
            writtenTestValue = static_cast<uint8_t>(writtenTestValue | val);
        }
        ASSERT_EQ(testValue, writtenTestValue) << "Offset: " << offset;
    }
}

TEST_F(BitStreamWriterTest, writeUnsignedBits32)
{
    // check invalid bitlength acceptance
    const std::array<uint8_t, 3> numBitsArray = {255, 0, 33};
    for (uint8_t numBits : numBitsArray)
    {
        ASSERT_THROW(m_externalBufferWriter.writeUnsignedBits32(0, numBits), CppRuntimeException);
        ASSERT_THROW(m_externalBufferWriter.writeUnsignedBits32(1, numBits), CppRuntimeException);
    }

    // check value out of range
    for (uint32_t i = 1; i < 32; ++i)
    {
        const uint32_t maxUnsigned = static_cast<uint32_t>((UINT64_C(1) << i) - 1);
        m_externalBufferWriter.writeUnsignedBits32(maxUnsigned, static_cast<uint8_t>(i));

        const uint32_t maxUnsignedViolation = maxUnsigned + 1;
        ASSERT_THROW(m_externalBufferWriter.writeUnsignedBits32(maxUnsignedViolation, static_cast<uint8_t>(i)),
                CppRuntimeException);
    }
}

TEST_F(BitStreamWriterTest, writeUnsignedBits64)
{
    // check invalid bitlength acceptance
    const std::array<uint8_t, 3> numBitsArray = {255, 0, 65};
    for (uint8_t numBits : numBitsArray)
    {
        ASSERT_THROW(m_externalBufferWriter.writeUnsignedBits64(0, numBits), CppRuntimeException);
        ASSERT_THROW(m_externalBufferWriter.writeUnsignedBits64(1, numBits), CppRuntimeException);
    }

    // check value out of range
    for (uint32_t i = 1; i < 64; ++i)
    {
        const uint64_t maxUnsigned = (UINT64_C(1) << i) - 1;
        m_externalBufferWriter.writeUnsignedBits64(maxUnsigned, static_cast<uint8_t>(i));

        const uint64_t maxUnsignedViolation = maxUnsigned + 1;
        ASSERT_THROW(m_externalBufferWriter.writeUnsignedBits64(maxUnsignedViolation, static_cast<uint8_t>(i)),
                CppRuntimeException);
    }
}

TEST_F(BitStreamWriterTest, writeSignedBits32)
{
    // check invalid bitlength acceptance
    const std::array<uint8_t, 3> numBitsArray = {255, 0, 33};
    for (uint8_t numBits : numBitsArray)
    {
        ASSERT_THROW(m_externalBufferWriter.writeSignedBits32(0, numBits), CppRuntimeException);
        ASSERT_THROW(m_externalBufferWriter.writeSignedBits32(1, numBits), CppRuntimeException);
    }

    // check value out of range
    for (uint32_t i = 1; i < 32; ++i)
    {
        const int32_t minSigned = -static_cast<int32_t>(1U << (i - 1U));
        const int32_t maxSigned = static_cast<int32_t>((1U << (i - 1U)) - 1U);
        m_externalBufferWriter.writeSignedBits32(minSigned, static_cast<uint8_t>(i));
        m_externalBufferWriter.writeSignedBits32(maxSigned, static_cast<uint8_t>(i));

        const int32_t minSignedViolation = minSigned - 1;
        const int32_t maxSignedViolation = maxSigned + 1;
        ASSERT_THROW(m_externalBufferWriter.writeSignedBits32(minSignedViolation, static_cast<uint8_t>(i)),
                CppRuntimeException);
        ASSERT_THROW(m_externalBufferWriter.writeSignedBits32(maxSignedViolation, static_cast<uint8_t>(i)),
                CppRuntimeException);
    }
}

TEST_F(BitStreamWriterTest, writeSignedBits64)
{
    // check invalid bitlength acceptance
    const std::array<uint8_t, 3> numBitsArray = {255, 0, 65};
    for (uint8_t numBits : numBitsArray)
    {
        ASSERT_THROW(m_externalBufferWriter.writeSignedBits64(0, numBits), CppRuntimeException);
        ASSERT_THROW(m_externalBufferWriter.writeSignedBits64(1, numBits), CppRuntimeException);
    }

    // check value out of range
    for (int i = 1; i < 64; ++i)
    {
        const int64_t minSigned = -(INT64_C(1) << (i - 1));
        const int64_t maxSigned = (INT64_C(1) << (i - 1)) - 1;
        m_externalBufferWriter.writeSignedBits64(minSigned, static_cast<uint8_t>(i));
        m_externalBufferWriter.writeSignedBits64(maxSigned, static_cast<uint8_t>(i));

        const int64_t minSignedViolation = minSigned - 1;
        const int64_t maxSignedViolation = maxSigned + 1;
        ASSERT_THROW(m_externalBufferWriter.writeSignedBits64(minSignedViolation, static_cast<uint8_t>(i)),
                CppRuntimeException);
        ASSERT_THROW(m_externalBufferWriter.writeSignedBits64(maxSignedViolation, static_cast<uint8_t>(i)),
                CppRuntimeException);
    }
}

TEST_F(BitStreamWriterTest, writeVarInt64)
{
    // check value out of range
    const VarInt64 outOfRangeValue =
            static_cast<int64_t>(UINT64_C(1) << (6U + 7U + 7U + 7U + 7U + 7U + 7U + 8U));
    ASSERT_THROW(m_externalBufferWriter.writeVarInt64(outOfRangeValue), CppRuntimeException);
}

TEST_F(BitStreamWriterTest, writeVarInt32)
{
    // check value out of range
    const VarInt32 outOfRangeValue = static_cast<int32_t>(1U << (6U + 7U + 7U + 8U));
    ASSERT_THROW(m_externalBufferWriter.writeVarInt32(outOfRangeValue), CppRuntimeException);
}

TEST_F(BitStreamWriterTest, writeVarInt16)
{
    // check value out of range
    const VarInt16 outOfRangeValue = static_cast<int16_t>(1U << (6U + 8U));
    ASSERT_THROW(m_externalBufferWriter.writeVarInt16(outOfRangeValue), CppRuntimeException);
}

TEST_F(BitStreamWriterTest, writeVarUInt64)
{
    // check value out of range
    const VarUInt64 outOfRangeValue = UINT64_C(1) << (7U + 7U + 7U + 7U + 7U + 7U + 7U + 8U);
    ASSERT_THROW(m_externalBufferWriter.writeVarUInt64(outOfRangeValue), CppRuntimeException);
}

TEST_F(BitStreamWriterTest, writeVarUInt32)
{
    // check value out of range
    const VarUInt32 outOfRangeValue = UINT32_C(1) << (7U + 7U + 7U + 8U);
    ASSERT_THROW(m_externalBufferWriter.writeVarUInt32(outOfRangeValue), CppRuntimeException);
}

TEST_F(BitStreamWriterTest, writeVarUInt16)
{
    // check value out of range
    const VarUInt16 outOfRangeValue = static_cast<uint16_t>(1U << (7U + 8U));
    ASSERT_THROW(m_externalBufferWriter.writeVarUInt16(outOfRangeValue), CppRuntimeException);
}

TEST_F(BitStreamWriterTest, writeVarInt)
{
    ASSERT_NO_THROW(m_externalBufferWriter.writeVarInt(INT64_MIN));
    ASSERT_NO_THROW(m_externalBufferWriter.writeVarInt(INT64_MAX));
}

TEST_F(BitStreamWriterTest, writeVarUInt)
{
    ASSERT_NO_THROW(m_externalBufferWriter.writeVarUInt(0));
    ASSERT_NO_THROW(m_externalBufferWriter.writeVarUInt(UINT64_MAX));
}

TEST_F(BitStreamWriterTest, writeVarSize)
{
    // check value out of range
    const VarSize outOfRangeValue = UINT32_C(1) << (2U + 7U + 7U + 7U + 8U);
    ASSERT_THROW(m_externalBufferWriter.writeVarSize(outOfRangeValue), CppRuntimeException);
}

TEST_F(BitStreamWriterTest, writeBitBuffer)
{
    static const size_t bitBufferBitSize = 24;
    BitBuffer bitBuffer(std::vector<uint8_t>{0xAB, 0xAB, 0xAB}, bitBufferBitSize);

    {
        ASSERT_NO_THROW(m_externalBufferWriter.writeBitBuffer(bitBuffer));
        Span<const uint8_t> buffer = m_externalBufferWriter.getBuffer();
        // first byte is bit buffer size
        BitBuffer readBitBuffer{buffer.last(buffer.size() - 1), bitBufferBitSize};
        ASSERT_EQ(bitBuffer, readBitBuffer);
    }

    ASSERT_NO_THROW(m_dummyBufferWriter.writeBitBuffer(bitBuffer));
    ASSERT_EQ(bitBufferBitSize + 8, m_dummyBufferWriter.getBitPosition()); // first byte is bit buffer size
}

TEST_F(BitStreamWriterTest, writeAlignedValuesUpToTheLastByte)
{
    const std::string_view stringValue = "zserio";
    const std::array<uint8_t, 3> bytesValue = {0xAB, 0xCD, 0xEF};
    const BitBuffer bitBufferValue(std::vector<uint8_t>{0x12, 0x34}, 16);
    const auto writeValues = [&](BitStreamWriter& writer) {
        // one byte before each value, then each value as its size in one byte followed by its bytes
        writer.writeUnsignedBits32(0x01, 8);
        writer.writeString(stringValue);
        writer.writeUnsignedBits32(0x02, 8);
        writer.writeBytes(bytesValue);
        writer.writeUnsignedBits32(0x03, 8);
        writer.writeBitBuffer(bitBufferValue);
    };

    const std::vector<uint8_t> expectedBuffer = {
            0x01, 6, 'z', 's', 'e', 'r', 'i', 'o', 0x02, 3, 0xAB, 0xCD, 0xEF, 0x03, 16, 0x12, 0x34};
    std::vector<uint8_t> buffer(expectedBuffer.size(), 0xFF);
    BitStreamWriter writer(buffer.data(), buffer.size());
    writeValues(writer);
    ASSERT_EQ(writer.getBufferBitSize(), writer.getBitPosition());
    ASSERT_EQ(expectedBuffer, buffer);

    BitBuffer bitBuffer(expectedBuffer.size() * 8);
    BitStreamWriter bitBufferWriter(bitBuffer);
    writeValues(bitBufferWriter);
    ASSERT_EQ(bitBuffer.getBitSize(), bitBufferWriter.getBitPosition());
    ASSERT_EQ(BitBuffer(expectedBuffer), bitBuffer);

    writeValues(m_dummyBufferWriter);
    ASSERT_EQ(expectedBuffer.size() * 8, m_dummyBufferWriter.getBitPosition());
}

TEST_F(BitStreamWriterTest, writeAlignedValuesAtTheLargestBitPosition)
{
    // byte-aligned position from which only the size of a value fits below the largest bit position
    const size_t bitPosition = std::numeric_limits<size_t>::max() - 15;
    const std::array<uint8_t, 1> bytesValue = {0xAB};
    const BitBuffer bitBufferValue(std::vector<uint8_t>{0xAB}, 8);

    m_dummyBufferWriter.setBitPosition(bitPosition);
    m_dummyBufferWriter.writeString("");
    ASSERT_EQ(bitPosition + 8, m_dummyBufferWriter.getBitPosition());

    m_dummyBufferWriter.setBitPosition(bitPosition);
    ASSERT_THROW(m_dummyBufferWriter.writeString("a"), CppRuntimeException);

    m_dummyBufferWriter.setBitPosition(bitPosition);
    ASSERT_THROW(m_dummyBufferWriter.writeBytes(bytesValue), CppRuntimeException);

    m_dummyBufferWriter.setBitPosition(bitPosition);
    ASSERT_THROW(m_dummyBufferWriter.writeBitBuffer(bitBufferValue), CppRuntimeException);
}

TEST_F(BitStreamWriterTest, hasWriteBuffer)
{
    ASSERT_TRUE(m_externalBufferWriter.hasWriteBuffer());
    ASSERT_FALSE(m_dummyBufferWriter.hasWriteBuffer());
}

TEST_F(BitStreamWriterTest, getWriteBuffer)
{
    ASSERT_EQ(m_externalBuffer.data(), m_externalBufferWriter.getWriteBuffer());

    ASSERT_EQ(nullptr, m_dummyBufferWriter.getWriteBuffer());
}

TEST_F(BitStreamWriterTest, getBuffer)
{
    ASSERT_EQ(m_externalBuffer.data(), m_externalBufferWriter.getBuffer().data());

    ASSERT_EQ(nullptr, m_dummyBufferWriter.getBuffer().data());
}

TEST_F(BitStreamWriterTest, dummyBufferTest)
{
    m_dummyBufferWriter.writeUnsignedBits32(1, 1);
    m_dummyBufferWriter.alignTo(4);
    m_dummyBufferWriter.writeUnsignedBits32(1, 1);
    m_dummyBufferWriter.alignTo(4);
    m_dummyBufferWriter.writeUnsignedBits32(37, 11);
    m_dummyBufferWriter.alignTo(8);
    m_dummyBufferWriter.writeUnsignedBits32(1, 1);
    ASSERT_EQ(25, m_dummyBufferWriter.getBitPosition());
}

} // namespace zserio
