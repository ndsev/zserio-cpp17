/**
 * \file
 * It provides methods for serialization and deserialization of Zserio generated objects.
 *
 * \note Please note that file operations allocate memory as needed and are not designed to use allocators.
 */

#ifndef ZSERIO_SERIALIZE_UTIL_H_INC
#define ZSERIO_SERIALIZE_UTIL_H_INC

#include <string_view>
#include <type_traits>
#include <utility>

#include "zserio/BitBuffer.h"
#include "zserio/BitPositionUtil.h"
#include "zserio/BitSize.h"
#include "zserio/BitStreamReader.h"
#include "zserio/BitStreamWriter.h"
#include "zserio/DataView.h"
#include "zserio/FileUtil.h"
#include "zserio/Traits.h"
#include "zserio/View.h"

namespace zserio
{

namespace detail
{

/**
 * Trait used to check whether the type is one of the reader options (ArrayPreallocation or ReadLimits), which
 * can never be the data of a Zserio object.
 */
template <typename T>
inline constexpr bool is_read_option_v = std::is_same_v<std::remove_cv_t<T>, ArrayPreallocation> ||
        std::is_same_v<std::remove_cv_t<T>, ReadLimits>;

} // namespace detail

/**
 * Serializes Zserio object using Data to bit buffer using given allocator.
 *
 * Before serialization, the method properly calls `initializeOffsets()` and `validate()` method on the given
 * Zserio object.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/pmr/PropagatingPolymorphicAllocator.h>
 *     #include <zserio/SerializeUtil.h>
 *
 *     const zserio::pmr::PropagatingPolymorphicAllocator<> allocator;
 *     SomeZserioObject objectData;
 *     const zserio::BasicBitBuffer<zserio::pmr::PropagatingPolymorphicAllocator<>> bitBuffer =
 *             zserio::serialize(objectData, allocator);
 * \endcode
 *
 * \param data Data of Zserio object to serialize.
 * \param allocator Allocator to use to allocate bit buffer.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return Bit buffer containing the serialized object.
 *
 * \throw CppRuntimeException When serialization fails.
 */
template <typename T, typename ALLOC, typename... ARGS, std::enable_if_t<is_allocator_v<ALLOC>, int> = 0>
BasicBitBuffer<ALLOC> serialize(const T& data, const ALLOC& allocator, ARGS&&... arguments)
{
    const View<T> view(data, std::forward<ARGS>(arguments)...);

    return serialize(view, allocator);
}

/**
 * Serializes Zserio object using Data to vector of bytes using given allocator.
 *
 * Before serialization, the method properly calls `initializeOffsets()` and `validate()` method on the given
 * Zserio object.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/pmr/PropagatingPolymorphicAllocator.h>
 *     #include <zserio/SerializeUtil.h>
 *
 *     const zserio::pmr::PropagatingPolymorphicAllocator<> allocator;
 *     SomeZserioObject objectData(allocator);
 *     zserio::View<SomeZserioObject> objectView(objectData);
 *     const zserio::vector<uint8_t, zserio::pmr::PropagatingPolymorphicAllocator<>> buffer =
 *             zserio::serializeToBytes(objectView, allocator);
 * \endcode
 *
 * \param object Generated object to serialize.
 * \param allocator Allocator to use to allocate vector.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return Vector of bytes containing the serialized object.
 *
 * \throw CppRuntimeException When serialization fails.
 */
template <typename T, typename ALLOC, typename... ARGS, std::enable_if_t<is_allocator_v<ALLOC>, int> = 0>
Vector<uint8_t, ALLOC> serializeToBytes(const T& data, const ALLOC& allocator, ARGS&&... arguments)
{
    const View<T> view(data, std::forward<ARGS>(arguments)...);

    return serializeToBytes(view, allocator);
}

/**
 * Serializes Zserio object using Data to bit buffer.
 *
 * The memory for serialization is allocated using new allocator of the type defined by the Zserio object.
 *
 * Before serialization, the method properly calls `initializeOffsets()` and `validate()` method on the given
 * Zserio object.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     SomeZserioObject objectData;
 *     const auto bitBuffer = zserio::serialize(objectData);
 * \endcode
 *
 * \param data Data of Zserio object to serialize.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return Bit buffer containing the serialized object.
 *
 * \throw CppRuntimeException When serialization fails.
 */
template <typename T, typename... ARGS,
        typename std::enable_if_t<!is_first_allocator_v<ARGS...> && !is_first_array_preallocation_v<ARGS...>,
                int> = 0>
BasicBitBuffer<typename T::allocator_type> serialize(const T& data, ARGS&&... arguments)
{
    return serialize(data, typename T::allocator_type(), std::forward<ARGS>(arguments)...);
}

/**
 * Serializes Zserio object using Data to vector of bytes.
 *
 * Before serialization, the method properly calls `initializeOffsets()` and `validate()` method on the given
 * Zserio object.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/pmr/PropagatingPolymorphicAllocator.h>
 *     #include <zserio/SerializeUtil.h>
 *
 *     const zserio::pmr::PropagatingPolymorphicAllocator<> allocator;
 *     SomeZserioObject objectData(allocator);
 *     zserio::View<SomeZserioObject> objectView(objectData);
 *     const zserio::vector<uint8_t, zserio::pmr::PropagatingPolymorphicAllocator<>> buffer =
 *             zserio::serializeToBytes(objectView, allocator);
 * \endcode
 *
 * \param object Generated object to serialize.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return Vector of bytes containing the serialized object.
 *
 * \throw CppRuntimeException When serialization fails.
 */
template <typename T, typename... ARGS,
        typename std::enable_if_t<!is_first_allocator_v<ARGS...> && !is_first_array_preallocation_v<ARGS...>,
                int> = 0>
Vector<uint8_t, typename T::allocator_type> serializeToBytes(const T& data, ARGS&&... arguments)
{
    return serializeToBytes(data, typename T::allocator_type(), std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes bit buffer to instance of generated object.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     SomeZserioObject objectData;
 *     const zserio::BitBuffer bitBuffer = zserio::serialize(objectData);
 *     zserio::View<SomeZserioObject> objectView = zserio::deserialize(bitBuffer,
 *             zserio::ArrayPreallocation(1024), objectData);
 * \endcode
 *
 * \param buffer Bit buffer to use.
 * \param maxArrayPrealloc Maximum initial array allocation.
 * \param data Data of Zserio object to fill.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return View of Zserio object created from the given bit buffer.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename ALLOC, typename... ARGS, std::enable_if_t<!detail::is_read_option_v<T>, int> = 0>
View<T> deserialize(
        const BasicBitBuffer<ALLOC>& buffer, ArrayPreallocation maxArrayPrealloc, T& data, ARGS&&... arguments)
{
    return deserialize(buffer, maxArrayPrealloc, ReadLimits(), data, std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes bit buffer to instance of generated object with the given read limits.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     SomeZserioObject objectData;
 *     const zserio::BitBuffer bitBuffer = zserio::serialize(objectData);
 *     zserio::ReadLimits readLimits;
 *     readLimits.setMemoryLimit(256 * 1024 * 1024);
 *     zserio::View<SomeZserioObject> objectView = zserio::deserialize(bitBuffer,
 *             zserio::ArrayPreallocation(1024), readLimits, objectData);
 * \endcode
 *
 * \param buffer Bit buffer to use.
 * \param maxArrayPrealloc Maximum initial array allocation.
 * \param readLimits Limits which bound the memory created while reading.
 * \param data Data of Zserio object to fill.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return View of Zserio object created from the given bit buffer.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename ALLOC, typename... ARGS, std::enable_if_t<!detail::is_read_option_v<T>, int> = 0>
View<T> deserialize(const BasicBitBuffer<ALLOC>& buffer, ArrayPreallocation maxArrayPrealloc,
        const ReadLimits& readLimits, T& data, ARGS&&... arguments)
{
    BitStreamReader reader(buffer, maxArrayPrealloc, readLimits);

    return detail::read(reader, data, std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes bit buffer to instance of generated object with the given read limits.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     SomeZserioObject objectData;
 *     const zserio::BitBuffer bitBuffer = zserio::serialize(objectData);
 *     zserio::ReadLimits readLimits;
 *     readLimits.setMemoryLimit(256 * 1024 * 1024);
 *     zserio::View<SomeZserioObject> objectView = zserio::deserialize(bitBuffer, readLimits, objectData);
 * \endcode
 *
 * \param buffer Bit buffer to use.
 * \param readLimits Limits which bound the memory created while reading.
 * \param data Data of Zserio object to fill.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return View of Zserio object created from the given bit buffer.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename ALLOC, typename... ARGS, std::enable_if_t<!detail::is_read_option_v<T>, int> = 0>
View<T> deserialize(
        const BasicBitBuffer<ALLOC>& buffer, const ReadLimits& readLimits, T& data, ARGS&&... arguments)
{
    return deserialize(buffer, ArrayPreallocation(), readLimits, data, std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes bit buffer to instance of generated object.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     SomeZserioObject objectData;
 *     const zserio::BitBuffer bitBuffer = zserio::serialize(objectData);
 *     zserio::View<SomeZserioObject> objectView = zserio::deserialize(bitBuffer, objectData);
 * \endcode
 *
 * \param buffer Bit buffer to use.
 * \param data Data of Zserio object to fill.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return View of Zserio object created from the given bit buffer.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename ALLOC, typename... ARGS, std::enable_if_t<!detail::is_read_option_v<T>, int> = 0>
View<T> deserialize(const BasicBitBuffer<ALLOC>& buffer, T& data, ARGS&&... arguments)
{
    return deserialize(buffer, ArrayPreallocation(), ReadLimits(), data, std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes byte buffer to instance of generated object.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     SomeZserioObject objectData;
 *     const auto buffer = zserio::serializeToBytes(objectData);
 *     zserio::View<SomeZserioObject> objectView = zserio::deserializeFromBytes(buffer,
 *             zserio::ArrayPreallocation(1024*1024), objectData);
 * \endcode
 *
 * \param buffer Byte buffer to use.
 * \param maxArrayPrealloc Maximum initial array allocation.
 * \param data Data of Zserio object to fill.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return View of Zserio object created from the given bit buffer.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename... ARGS, std::enable_if_t<!detail::is_read_option_v<T>, int> = 0>
View<T> deserializeFromBytes(
        Span<const uint8_t> buffer, ArrayPreallocation maxArrayPrealloc, T& data, ARGS&&... arguments)
{
    return deserializeFromBytes(buffer, maxArrayPrealloc, ReadLimits(), data, std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes byte buffer to instance of generated object with the given read limits.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     SomeZserioObject objectData;
 *     const auto buffer = zserio::serializeToBytes(objectData);
 *     zserio::ReadLimits readLimits;
 *     readLimits.setMemoryLimit(256 * 1024 * 1024);
 *     zserio::View<SomeZserioObject> objectView = zserio::deserializeFromBytes(buffer,
 *             zserio::ArrayPreallocation(1024*1024), readLimits, objectData);
 * \endcode
 *
 * \param buffer Byte buffer to use.
 * \param maxArrayPrealloc Maximum initial array allocation.
 * \param readLimits Limits which bound the memory created while reading.
 * \param data Data of Zserio object to fill.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return View of Zserio object created from the given bit buffer.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename... ARGS, std::enable_if_t<!detail::is_read_option_v<T>, int> = 0>
View<T> deserializeFromBytes(Span<const uint8_t> buffer, ArrayPreallocation maxArrayPrealloc,
        const ReadLimits& readLimits, T& data, ARGS&&... arguments)
{
    BitStreamReader reader(buffer, maxArrayPrealloc, readLimits);

    return detail::read(reader, data, std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes byte buffer to instance of generated object with the given read limits.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     SomeZserioObject objectData;
 *     const auto buffer = zserio::serializeToBytes(objectData);
 *     zserio::ReadLimits readLimits;
 *     readLimits.setMemoryLimit(256 * 1024 * 1024);
 *     zserio::View<SomeZserioObject> objectView = zserio::deserializeFromBytes(buffer, readLimits, objectData);
 * \endcode
 *
 * \param buffer Byte buffer to use.
 * \param readLimits Limits which bound the memory created while reading.
 * \param data Data of Zserio object to fill.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return View of Zserio object created from the given bit buffer.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename... ARGS, std::enable_if_t<!detail::is_read_option_v<T>, int> = 0>
View<T> deserializeFromBytes(
        Span<const uint8_t> buffer, const ReadLimits& readLimits, T& data, ARGS&&... arguments)
{
    return deserializeFromBytes(
            buffer, ArrayPreallocation(), readLimits, data, std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes byte buffer to instance of generated object.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     SomeZserioObject objectData;
 *     const auto buffer = zserio::serializeToBytes(objectData);
 *     zserio::View<SomeZserioObject> objectView = zserio::deserializeFromBytes(buffer, objectData);
 * \endcode
 *
 * \param buffer Byte buffer to use.
 * \param data Data of Zserio object to fill.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return View of Zserio object created from the given bit buffer.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename... ARGS, std::enable_if_t<!detail::is_read_option_v<T>, int> = 0>
View<T> deserializeFromBytes(Span<const uint8_t> buffer, T& data, ARGS&&... arguments)
{
    return deserializeFromBytes(
            buffer, ArrayPreallocation(), ReadLimits(), data, std::forward<ARGS>(arguments)...);
}

/**
 * Serializes Zserio object using View to bit buffer using given allocator.
 *
 * Before serialization, the method properly calls `initializeOffsets()` and `validate()` method on the given
 * Zserio object.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/pmr/PropagatingPolymorphicAllocator.h>
 *     #include <zserio/SerializeUtil.h>
 *
 *     const zserio::pmr::PropagatingPolymorphicAllocator<> allocator;
 *     SomeZserioObject objectData;
 *     zserio::View<SomeZserioObject> objectView(objectData);
 *     const zserio::BasicBitBuffer<zserio::pmr::PropagatingPolymorphicAllocator<>> bitBuffer =
 *             zserio::serialize(objectView, allocator);
 * \endcode
 *
 * \param view View of Zserio object to serialize.
 * \param allocator Allocator to use to allocate bit buffer.
 *
 * \return Bit buffer containing the serialized object.
 *
 * \throw CppRuntimeException When validation or serialization fails.
 */
template <typename T, typename ALLOC>
BasicBitBuffer<ALLOC> serialize(const View<T>& view, const ALLOC& allocator)
{
    detail::validate(view, "");
    const BitSize bitSize = detail::initializeOffsets(view, 0);
    BasicBitBuffer<ALLOC> buffer(bitSize, allocator);
    BitStreamWriter writer(buffer);
    detail::write(writer, view);

    return buffer;
}

/**
 * Serializes Zserio object using View to vector of bytes using given allocator.
 *
 * Before serialization, the method properly calls `initializeOffsets()` and `validate()` method on the given
 * Zserio object.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/pmr/PropagatingPolymorphicAllocator.h>
 *     #include <zserio/SerializeUtil.h>
 *
 *     const zserio::pmr::PropagatingPolymorphicAllocator<> allocator;
 *     SomeZserioObject objectData(allocator);
 *     zserio::View<SomeZserioObject> objectView(objectData);
 *     const zserio::vector<uint8_t, zserio::pmr::PropagatingPolymorphicAllocator<>> buffer =
 *             zserio::serializeToBytes(objectView, allocator);
 * \endcode
 *
 * \param object Generated object to serialize.
 * \param allocator Allocator to use to allocate vector.
 *
 * \return Vector of bytes containing the serialized object.
 *
 * \throw CppRuntimeException When serialization fails.
 */
template <typename T, typename ALLOC>
Vector<uint8_t, ALLOC> serializeToBytes(const View<T>& view, const ALLOC& allocator)
{
    detail::validate(view, "");
    const BitSize bitSize = detail::initializeOffsets(view, 0);
    Vector<uint8_t, ALLOC> buffer(bitSizeToByteSize(bitSize), allocator);
    BitStreamWriter writer(buffer);
    detail::write(writer, view);

    return buffer;
}

/**
 * Serializes Zserio object using View to bit buffer.
 *
 * The memory for serialization is allocated using new allocator of the type defined by the Zserio object.
 *
 * Before serialization, the method properly calls `initializeOffsets()` and `validate()` method on the given
 * Zserio object.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     SomeZserioObject objectData;
 *     zserio::View<SomeZserioObject> objectView(objectData);
 *     const auto bitBuffer = zserio::serialize(objectView);
 * \endcode
 *
 * \param view View of Zserio object to serialize.
 *
 * \return Bit buffer containing the serialized object.
 *
 * \throw CppRuntimeException When serialization fails.
 */
template <typename T>
BasicBitBuffer<typename T::allocator_type> serialize(const View<T>& view)
{
    return serialize(view, typename T::allocator_type());
}

/**
 * Serializes Zserio object using View to vector of bytes.
 *
 * Before serialization, the method properly calls `initializeOffsets()` and `validate()` method on the given
 * Zserio object.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     SomeZserioObject objectData;
 *     zserio::View<SomeZserioObject> objectView(objectData);
 *     const auto buffer = zserio::serializeToBytes(objectView);
 * \endcode
 *
 * \param object Generated object to serialize.
 *
 * \return Vector of bytes containing the serialized object.
 *
 * \throw CppRuntimeException When serialization fails.
 */
template <typename T>
Vector<uint8_t, typename T::allocator_type> serializeToBytes(const View<T>& view)
{
    return serializeToBytes(view, typename T::allocator_type());
}

/**
 * Serializes Zserio object using DataView to bit buffer using given allocator.
 *
 * Note that it doesn't need to call validate since the data view in already consistent.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/pmr/PropagatingPolymorphicAllocator.h>
 *     #include <zserio/SerializeUtil.h>
 *
 *     const zserio::pmr::PropagatingPolymorphicAllocator<> allocator;
 *     SomeZserioObject objectData;
 *     zserio::DataView<SomeZserioObject> objectDataView(objectData);
 *     const zserio::BasicBitBuffer<zserio::pmr::PropagatingPolymorphicAllocator<>> bitBuffer =
 *             zserio::serialize(objectDataView, allocator);
 * \endcode
 *
 * \param dataView DataView with Zserio object to serialize.
 * \param allocator Allocator to use to allocate bit buffer.
 *
 * \return Bit buffer containing the serialized object.
 *
 * \throw CppRuntimeException When validation or serialization fails.
 */
template <typename T, typename ALLOC>
BasicBitBuffer<ALLOC> serialize(const DataView<T>& dataView, const ALLOC& allocator)
{
    // there is no need to set offsets or call validation here, DataView is already consistent
    size_t bitSize = detail::bitSizeOf(dataView, 0);
    BasicBitBuffer<ALLOC> buffer(bitSize, allocator);
    BitStreamWriter writer(buffer);

    detail::write(writer, dataView);
    return buffer;
}

/**
 * Serializes Zserio object using DataView to vector of bytes using given allocator.
 *
 * Before serialization, the method properly calls `initializeOffsets()` and `validate()` method on the given
 * Zserio object.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/pmr/PropagatingPolymorphicAllocator.h>
 *     #include <zserio/SerializeUtil.h>
 *
 *     const zserio::pmr::PropagatingPolymorphicAllocator<> allocator;
 *     SomeZserioObject objectData(allocator);
 *     zserio::DataView<SomeZserioObject> objectView(objectData);
 *     const auto buffer = zserio::serializeToBytes(objectView, allocator);
 * \endcode
 *
 * \param dataView DataView with Zserio object to serialize.
 * \param allocator Allocator to use to allocate vector.
 *
 * \return Vector of bytes containing the serialized object.
 *
 * \throw CppRuntimeException When serialization fails.
 */
template <typename T, typename ALLOC>
Vector<uint8_t, ALLOC> serializeToBytes(const DataView<T>& dataView, const ALLOC& allocator)
{
    // there is no need to set offsets or call validation here, DataView is already consistent
    size_t bitSize = detail::bitSizeOf(dataView, 0);
    Vector<uint8_t, ALLOC> buffer(bitSizeToByteSize(bitSize), allocator);
    BitStreamWriter writer(buffer);

    detail::write(writer, dataView);
    return buffer;
}

/**
 * Serializes Zserio object using DataView to bit buffer.
 *
 * The memory for serialization is allocated using new allocator of the type defined by the Zserio object.
 *
 * Note that it doesn't need to call validate since the data view in already consistent.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     SomeZserioObject objectData;
 *     zserio::View<SomeZserioObject> objectView(objectData);
 *     const auto bitBuffer = zserio::serialize(objectView);
 * \endcode
 *
 * \param view View of Zserio object to serialize.
 *
 * \return Bit buffer containing the serialized object.
 *
 * \throw CppRuntimeException When serialization fails.
 */
template <typename T>
BasicBitBuffer<typename T::allocator_type> serialize(const DataView<T>& dataView)
{
    return serialize(dataView, typename T::allocator_type());
}

/**
 * Serializes Zserio object using DataView to vector of bytes.
 *
 * Before serialization, the method properly calls `initializeOffsets()` and `validate()` method on the given
 * Zserio object.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     SomeZserioObject objectData(allocator);
 *     zserio::DataView<SomeZserioObject> objectDataView(objectData);
 *     const auto buffer = zserio::serializeToBytes(objectDataView);
 * \endcode
 *
 * \param dataView DataView with Zserio object to serialize.
 *
 * \return Vector of bytes containing the serialized object.
 *
 * \throw CppRuntimeException When serialization fails.
 */
template <typename T>
Vector<uint8_t, typename T::allocator_type> serializeToBytes(const DataView<T>& dataView)
{
    return serializeToBytes(dataView, typename T::allocator_type());
}

/**
 * Deserializes bit buffer to DataView using given allocator.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/pmr/PropagatingPolymorphicAllocator.h>
 *     #include <zserio/SerializeUtil.h>
 *
 *     const zserio::pmr::PropagatingPolymorphicAllocator<> allocator;
 *     const auto bitBuffer = zserio::serialize(objectData, allocator);
 *     zserio::DataView<SomeZserioObject> objectView = zserio::deserialize(bitBuffer,
 *             zserio::ArrayPreallocation(1024*1024), allocator);
 * \endcode
 *
 * \param buffer Bit buffer to use.
 * \param maxArrayPreallocation Maximum initial array allocation.
 * \param allocator Allocator to use to allocate data for DataView.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return DataView of Zserio object created from the given bit buffer.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename ALLOC, typename... ARGS>
DataView<T> deserialize(const BasicBitBuffer<ALLOC>& buffer, ArrayPreallocation maxArrayPreallocation,
        const typename T::allocator_type& allocator, ARGS&&... arguments)
{
    return deserialize<T>(
            buffer, maxArrayPreallocation, ReadLimits(), allocator, std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes bit buffer to DataView using given allocator and read limits.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/pmr/PropagatingPolymorphicAllocator.h>
 *     #include <zserio/SerializeUtil.h>
 *
 *     const zserio::pmr::PropagatingPolymorphicAllocator<> allocator;
 *     const auto bitBuffer = zserio::serialize(objectData, allocator);
 *     zserio::ReadLimits readLimits;
 *     readLimits.setMemoryLimit(256 * 1024 * 1024);
 *     zserio::DataView<SomeZserioObject> objectView = zserio::deserialize(bitBuffer,
 *             zserio::ArrayPreallocation(1024*1024), readLimits, allocator);
 * \endcode
 *
 * \param buffer Bit buffer to use.
 * \param maxArrayPreallocation Maximum initial array allocation.
 * \param readLimits Limits which bound the memory created while reading.
 * \param allocator Allocator to use to allocate data for DataView.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return DataView of Zserio object created from the given bit buffer.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename ALLOC, typename... ARGS>
DataView<T> deserialize(const BasicBitBuffer<ALLOC>& buffer, ArrayPreallocation maxArrayPreallocation,
        const ReadLimits& readLimits, const typename T::allocator_type& allocator, ARGS&&... arguments)
{
    BitStreamReader reader(buffer, maxArrayPreallocation, readLimits);
    T data{allocator};

    return DataView<T>(reader, std::move(data), std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes bit buffer to DataView using given allocator and read limits.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/pmr/PropagatingPolymorphicAllocator.h>
 *     #include <zserio/SerializeUtil.h>
 *
 *     const zserio::pmr::PropagatingPolymorphicAllocator<> allocator;
 *     const auto bitBuffer = zserio::serialize(objectData, allocator);
 *     zserio::ReadLimits readLimits;
 *     readLimits.setMemoryLimit(256 * 1024 * 1024);
 *     zserio::DataView<SomeZserioObject> objectView = zserio::deserialize(bitBuffer, readLimits, allocator);
 * \endcode
 *
 * \param buffer Bit buffer to use.
 * \param readLimits Limits which bound the memory created while reading.
 * \param allocator Allocator to use to allocate data for DataView.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return DataView of Zserio object created from the given bit buffer.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename ALLOC, typename... ARGS>
DataView<T> deserialize(const BasicBitBuffer<ALLOC>& buffer, const ReadLimits& readLimits,
        const typename T::allocator_type& allocator, ARGS&&... arguments)
{
    return deserialize<T>(
            buffer, ArrayPreallocation(), readLimits, allocator, std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes bit buffer to DataView using given allocator.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/pmr/PropagatingPolymorphicAllocator.h>
 *     #include <zserio/SerializeUtil.h>
 *
 *     const zserio::pmr::PropagatingPolymorphicAllocator<> allocator;
 *     const auto bitBuffer = zserio::serialize(objectData, allocator);
 *     zserio::DataView<SomeZserioObject> objectView = zserio::deserialize(bitBuffer, allocator);
 * \endcode
 *
 * \param bitBuffer Bit buffer to use.
 * \param allocator Allocator to use to allocate data for DataView.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return DataView of Zserio object created from the given bit buffer.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename ALLOC, typename... ARGS>
DataView<T> deserialize(
        const BasicBitBuffer<ALLOC>& buffer, const typename T::allocator_type& allocator, ARGS&&... arguments)
{
    return deserialize<T>(buffer, ArrayPreallocation(), allocator, std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes byte buffer to DataView using given allocator.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/pmr/PropagatingPolymorphicAllocator.h>
 *     #include <zserio/SerializeUtil.h>
 *
 *     const zserio::pmr::PropagatingPolymorphicAllocator<> allocator;
 *     const auto buffer = zserio::serializeToBytes(objectData, allocator);
 *     zserio::DataView<SomeZserioObject> objectView = zserio::deserializeFromBytes(buffer,
 *             zserio::ArrayPreallocation(1024*1024), allocator);
 * \endcode
 *
 * \param buffer Byte buffer to use.
 * \param allocator Allocator to use to allocate data for DataView.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return DataView of Zserio object created from the given bit buffer.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename... ARGS>
DataView<T> deserializeFromBytes(Span<const uint8_t> buffer, ArrayPreallocation maxArrayPreallocation,
        const typename T::allocator_type& allocator, ARGS&&... arguments)
{
    return deserializeFromBytes<T>(
            buffer, maxArrayPreallocation, ReadLimits(), allocator, std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes byte buffer to DataView using given allocator and read limits.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/pmr/PropagatingPolymorphicAllocator.h>
 *     #include <zserio/SerializeUtil.h>
 *
 *     const zserio::pmr::PropagatingPolymorphicAllocator<> allocator;
 *     const auto buffer = zserio::serializeToBytes(objectData, allocator);
 *     zserio::ReadLimits readLimits;
 *     readLimits.setMemoryLimit(256 * 1024 * 1024);
 *     zserio::DataView<SomeZserioObject> objectView = zserio::deserializeFromBytes(buffer,
 *             zserio::ArrayPreallocation(1024*1024), readLimits, allocator);
 * \endcode
 *
 * \param buffer Byte buffer to use.
 * \param maxArrayPreallocation Maximum initial array allocation.
 * \param readLimits Limits which bound the memory created while reading.
 * \param allocator Allocator to use to allocate data for DataView.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return DataView of Zserio object created from the given bit buffer.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename... ARGS>
DataView<T> deserializeFromBytes(Span<const uint8_t> buffer, ArrayPreallocation maxArrayPreallocation,
        const ReadLimits& readLimits, const typename T::allocator_type& allocator, ARGS&&... arguments)
{
    BitStreamReader reader(buffer, maxArrayPreallocation, readLimits);
    T data{allocator};

    return DataView<T>(reader, std::move(data), std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes byte buffer to DataView using given allocator and read limits.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/pmr/PropagatingPolymorphicAllocator.h>
 *     #include <zserio/SerializeUtil.h>
 *
 *     const zserio::pmr::PropagatingPolymorphicAllocator<> allocator;
 *     const auto buffer = zserio::serializeToBytes(objectData, allocator);
 *     zserio::ReadLimits readLimits;
 *     readLimits.setMemoryLimit(256 * 1024 * 1024);
 *     zserio::DataView<SomeZserioObject> objectView = zserio::deserializeFromBytes(buffer, readLimits,
 *             allocator);
 * \endcode
 *
 * \param buffer Byte buffer to use.
 * \param readLimits Limits which bound the memory created while reading.
 * \param allocator Allocator to use to allocate data for DataView.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return DataView of Zserio object created from the given bit buffer.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename... ARGS>
DataView<T> deserializeFromBytes(Span<const uint8_t> buffer, const ReadLimits& readLimits,
        const typename T::allocator_type& allocator, ARGS&&... arguments)
{
    return deserializeFromBytes<T>(
            buffer, ArrayPreallocation(), readLimits, allocator, std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes byte buffer to DataView using given allocator.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/pmr/PropagatingPolymorphicAllocator.h>
 *     #include <zserio/SerializeUtil.h>
 *
 *     const zserio::pmr::PropagatingPolymorphicAllocator<> allocator;
 *     const auto buffer = zserio::serializeToBytes(objectData, allocator);
 *     zserio::DataView<SomeZserioObject> objectView = zserio::deserializeFromBytes(buffer, allocator);
 * \endcode
 *
 * \param buffer Byte buffer to use.
 * \param allocator Allocator to use to allocate data for DataView.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return DataView of Zserio object created from the given bit buffer.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename... ARGS>
DataView<T> deserializeFromBytes(
        Span<const uint8_t> buffer, const typename T::allocator_type& allocator, ARGS&&... arguments)
{
    return deserializeFromBytes<T>(buffer, ArrayPreallocation(), allocator, std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes bit buffer to DataView.
 *
 * The memory for deserialization is allocated using new allocator of the type defined by the Zserio object.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     const zserio::BitBuffer bitBuffer = zserio::serialize(objectData);
 *     zserio::DataView<SomeZserioObject> objectView = zserio::deserialize(bitBuffer, allocator);
 * \endcode
 *
 * \param buffer Bit buffer to use.
 * \param maxArrayPreallocation Maximum initial array allocation.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return DataView of Zserio object created from the given bit buffer.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename ALLOC, typename... ARGS,
        std::enable_if_t<!is_first_allocator_v<ARGS...> && !is_first_read_limits_v<ARGS...>, int> = 0>
DataView<T> deserialize(
        const BasicBitBuffer<ALLOC>& buffer, ArrayPreallocation maxArrayAlloc, ARGS&&... arguments)
{
    return deserialize<T>(
            buffer, maxArrayAlloc, typename T::allocator_type(), std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes bit buffer to DataView with the given read limits.
 *
 * The memory for deserialization is allocated using new allocator of the type defined by the Zserio object.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     const zserio::BitBuffer bitBuffer = zserio::serialize(objectData);
 *     zserio::ReadLimits readLimits;
 *     readLimits.setMemoryLimit(256 * 1024 * 1024);
 *     zserio::DataView<SomeZserioObject> objectView = zserio::deserialize<SomeZserioObject>(bitBuffer,
 *             zserio::ArrayPreallocation(1024*1024), readLimits);
 * \endcode
 *
 * \param buffer Bit buffer to use.
 * \param maxArrayAlloc Maximum initial array allocation.
 * \param readLimits Limits which bound the memory created while reading.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return DataView of Zserio object created from the given bit buffer.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename ALLOC, typename... ARGS,
        std::enable_if_t<!is_first_allocator_v<ARGS...>, int> = 0>
DataView<T> deserialize(const BasicBitBuffer<ALLOC>& buffer, ArrayPreallocation maxArrayAlloc,
        const ReadLimits& readLimits, ARGS&&... arguments)
{
    return deserialize<T>(
            buffer, maxArrayAlloc, readLimits, typename T::allocator_type(), std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes bit buffer to DataView with the given read limits.
 *
 * The memory for deserialization is allocated using new allocator of the type defined by the Zserio object.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     const zserio::BitBuffer bitBuffer = zserio::serialize(objectData);
 *     zserio::ReadLimits readLimits;
 *     readLimits.setMemoryLimit(256 * 1024 * 1024);
 *     zserio::DataView<SomeZserioObject> objectView =
 *             zserio::deserialize<SomeZserioObject>(bitBuffer, readLimits);
 * \endcode
 *
 * \param buffer Bit buffer to use.
 * \param readLimits Limits which bound the memory created while reading.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return DataView of Zserio object created from the given bit buffer.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename ALLOC, typename... ARGS,
        std::enable_if_t<!is_first_allocator_v<ARGS...>, int> = 0>
DataView<T> deserialize(const BasicBitBuffer<ALLOC>& buffer, const ReadLimits& readLimits, ARGS&&... arguments)
{
    return deserialize<T>(buffer, ArrayPreallocation(), readLimits, typename T::allocator_type(),
            std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes bit buffer to DataView.
 *
 * The memory for deserialization is allocated using new allocator of the type defined by the Zserio object.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     const zserio::BitBuffer bitBuffer = zserio::serialize(objectData);
 *     zserio::DataView<SomeZserioObject> objectView = zserio::deserialize(bitBuffer, allocator);
 * \endcode
 *
 * \param bitBuffer Bit buffer to use.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return DataView of Zserio object created from the given bit buffer.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename ALLOC, typename... ARGS,
        std::enable_if_t<!is_first_allocator_v<ARGS...> && !is_first_array_preallocation_v<ARGS...> &&
                        !is_first_read_limits_v<ARGS...>,
                int> = 0>
DataView<T> deserialize(const BasicBitBuffer<ALLOC>& buffer, ARGS&&... arguments)
{
    return deserialize<T>(buffer, ArrayPreallocation(), std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes byte buffer to DataView.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     const auto buffer = zserio::serializeToBytes(objectData);
 *     zserio::DataView<SomeZserioObject> objectView = zserio::deserializeFromBytes(buffer);
 * \endcode
 *
 * \param buffer Byte buffer to use.
 * \param maxArrayPrealloc Maximum initial array allocation.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return DataView of Zserio object created from the given bit buffer.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename... ARGS,
        std::enable_if_t<!is_first_allocator_v<ARGS...> && !is_first_read_limits_v<ARGS...>, int> = 0>
DataView<T> deserializeFromBytes(
        Span<const uint8_t> buffer, ArrayPreallocation maxArrayPrealloc, ARGS&&... arguments)
{
    return deserializeFromBytes<T>(
            buffer, maxArrayPrealloc, typename T::allocator_type(), std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes byte buffer to DataView with the given read limits.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     const auto buffer = zserio::serializeToBytes(objectData);
 *     zserio::ReadLimits readLimits;
 *     readLimits.setMemoryLimit(256 * 1024 * 1024);
 *     zserio::DataView<SomeZserioObject> objectView = zserio::deserializeFromBytes<SomeZserioObject>(buffer,
 *             zserio::ArrayPreallocation(1024*1024), readLimits);
 * \endcode
 *
 * \param buffer Byte buffer to use.
 * \param maxArrayPrealloc Maximum initial array allocation.
 * \param readLimits Limits which bound the memory created while reading.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return DataView of Zserio object created from the given bit buffer.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename... ARGS, std::enable_if_t<!is_first_allocator_v<ARGS...>, int> = 0>
DataView<T> deserializeFromBytes(Span<const uint8_t> buffer, ArrayPreallocation maxArrayPrealloc,
        const ReadLimits& readLimits, ARGS&&... arguments)
{
    return deserializeFromBytes<T>(buffer, maxArrayPrealloc, readLimits, typename T::allocator_type(),
            std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes byte buffer to DataView with the given read limits.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     const auto buffer = zserio::serializeToBytes(objectData);
 *     zserio::ReadLimits readLimits;
 *     readLimits.setMemoryLimit(256 * 1024 * 1024);
 *     zserio::DataView<SomeZserioObject> objectView =
 *             zserio::deserializeFromBytes<SomeZserioObject>(buffer, readLimits);
 * \endcode
 *
 * \param buffer Byte buffer to use.
 * \param readLimits Limits which bound the memory created while reading.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return DataView of Zserio object created from the given bit buffer.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename... ARGS, std::enable_if_t<!is_first_allocator_v<ARGS...>, int> = 0>
DataView<T> deserializeFromBytes(Span<const uint8_t> buffer, const ReadLimits& readLimits, ARGS&&... arguments)
{
    return deserializeFromBytes<T>(buffer, ArrayPreallocation(), readLimits, typename T::allocator_type(),
            std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes byte buffer to DataView.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     const auto buffer = zserio::serializeToBytes(objectData);
 *     zserio::DataView<SomeZserioObject> objectView = zserio::deserializeFromBytes(buffer);
 * \endcode
 *
 * \param buffer Byte buffer to use.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return DataView of Zserio object created from the given bit buffer.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename... ARGS,
        std::enable_if_t<!is_first_allocator_v<ARGS...> && !is_first_array_preallocation_v<ARGS...> &&
                        !is_first_read_limits_v<ARGS...>,
                int> = 0>
DataView<T> deserializeFromBytes(Span<const uint8_t> buffer, ARGS&&... arguments)
{
    return deserializeFromBytes<T>(buffer, ArrayPreallocation(), std::forward<ARGS>(arguments)...);
}

/**
 * Serializes Zserio object using View to the file.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     SomeZserioObject objectData;
 *     zserio::View<SomeZserioObject> objectView(objectData);
 *     zserio::serializeToFile(objectView, "FileName.bin");
 * \endcode
 *
 * \param view View of Zserio object to serialize.
 * \param fileName File name to write.
 *
 * \throw CppRuntimeException When serialization fails.
 */
template <typename T>
void serializeToFile(const View<T>& view, std::string_view fileName)
{
    const auto bitBuffer = serialize(view);
    writeBufferToFile(bitBuffer, fileName);
}

/**
 * Serializes Zserio object using DataView to the file.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     SomeZserioObject objectData;
 *     zserio::DataView<SomeZserioObject> objectDataView(objectData);
 *     zserio::serializeToFile(objectDataView, "FileName.bin");
 * \endcode
 *
 * \param dataView DataView with Zserio object to serialize.
 * \param fileName File name to write.
 *
 * \throw CppRuntimeException When serialization fails.
 */
template <typename T>
void serializeToFile(const DataView<T>& dataView, std::string_view fileName)
{
    const auto bitBuffer = serialize(dataView);
    writeBufferToFile(bitBuffer, fileName);
}

/**
 * Serializes Zserio object using Data to the file.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     SomeZserioObject objectData;
 *     zserio::serializeToFile(objectData, "FileName.bin");
 * \endcode
 *
 * \param data Data of Zserio object to serialize.
 * \param fileName File name to write.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \throw CppRuntimeException When serialization fails.
 */
template <typename T, typename... ARGS>
void serializeToFile(const T& data, std::string_view fileName, ARGS&&... arguments)
{
    const View<T> view(data, std::forward<ARGS>(arguments)...);
    serializeToFile(view, fileName);
}

/**
 * Deserializes given file contents to instance of Zserio object.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     std::string_view fileName("FileName.bin");
 *     SomeZserioObject objectData;
 *     zserio::serializeToFile(objectData, fileName);
 *     zserio::View<SomeZserioObject> objectView = zserio::deserializeFromFile(fileName,
 *             zserio::ArrayPreallocation(1024*1024), objectData);
 * \endcode
 *
 * \note Please note that BitBuffer is always allocated using 'std::allocator<uint8_t>'.
 *
 * \param fileName File to use.
 * \param maxArrayPrealloc Maximum initial array allocation.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return View of Zserio object created from the given file.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename... ARGS, std::enable_if_t<!detail::is_read_option_v<T>, int> = 0>
View<T> deserializeFromFile(
        std::string_view fileName, ArrayPreallocation maxArrayPrealloc, T& data, ARGS&&... arguments)
{
    return deserializeFromFile(
            fileName, maxArrayPrealloc, ReadLimits(), data, std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes given file contents to instance of Zserio object with the given read limits.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     std::string_view fileName("FileName.bin");
 *     SomeZserioObject objectData;
 *     zserio::serializeToFile(objectData, fileName);
 *     zserio::ReadLimits readLimits;
 *     readLimits.setMemoryLimit(256 * 1024 * 1024);
 *     zserio::View<SomeZserioObject> objectView = zserio::deserializeFromFile(fileName,
 *             zserio::ArrayPreallocation(1024*1024), readLimits, objectData);
 * \endcode
 *
 * \note Please note that BitBuffer is always allocated using 'std::allocator<uint8_t>'.
 *
 * \param fileName File to use.
 * \param maxArrayPrealloc Maximum initial array allocation.
 * \param readLimits Limits which bound the memory created while reading.
 * \param data Data of Zserio object to fill.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return View of Zserio object created from the given file.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename... ARGS, std::enable_if_t<!detail::is_read_option_v<T>, int> = 0>
View<T> deserializeFromFile(std::string_view fileName, ArrayPreallocation maxArrayPrealloc,
        const ReadLimits& readLimits, T& data, ARGS&&... arguments)
{
    const BitBuffer bitBuffer = readBufferFromFile(fileName);
    return deserialize(bitBuffer, maxArrayPrealloc, readLimits, data, std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes given file contents to instance of Zserio object with the given read limits.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     std::string_view fileName("FileName.bin");
 *     SomeZserioObject objectData;
 *     zserio::serializeToFile(objectData, fileName);
 *     zserio::ReadLimits readLimits;
 *     readLimits.setMemoryLimit(256 * 1024 * 1024);
 *     zserio::View<SomeZserioObject> objectView =
 *             zserio::deserializeFromFile(fileName, readLimits, objectData);
 * \endcode
 *
 * \note Please note that BitBuffer is always allocated using 'std::allocator<uint8_t>'.
 *
 * \param fileName File to use.
 * \param readLimits Limits which bound the memory created while reading.
 * \param data Data of Zserio object to fill.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return View of Zserio object created from the given file.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename... ARGS, std::enable_if_t<!detail::is_read_option_v<T>, int> = 0>
View<T> deserializeFromFile(
        std::string_view fileName, const ReadLimits& readLimits, T& data, ARGS&&... arguments)
{
    return deserializeFromFile(
            fileName, ArrayPreallocation(), readLimits, data, std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes given file contents to instance of Zserio object.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     std::string_view fileName("FileName.bin");
 *     SomeZserioObject objectData;
 *     zserio::serializeToFile(objectData, fileName);
 *     zserio::View<SomeZserioObject> objectView = zserio::deserializeFromFile(fileName, objectData);
 * \endcode
 *
 * \note Please note that BitBuffer is always allocated using 'std::allocator<uint8_t>'.
 *
 * \param fileName File to use.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return View of Zserio object created from the given file.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename... ARGS, std::enable_if_t<!detail::is_read_option_v<T>, int> = 0>
View<T> deserializeFromFile(std::string_view fileName, T& data, ARGS&&... arguments)
{
    return deserializeFromFile(
            fileName, ArrayPreallocation(), ReadLimits(), data, std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes given file contents to DataView with Zserio object.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     std::string_view fileName("FileName.bin");
 *     SomeZserioObject objectData;
 *     zserio::serializeToFile(objectData, fileName);
 *     zserio::DataView<SomeZserioObject> objectDataView = zserio::deserializeFromFile(fileName,
 *             zserio::ArrayPreallocation(1024*1024));
 * \endcode
 *
 * \note Please note that BitBuffer is always allocated using 'std::allocator<uint8_t>'.
 *
 * \param fileName File to use.
 * \param maxArrayPrealloc Maximum initial array allocation.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return View of Zserio object created from the given file.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename... ARGS, std::enable_if_t<!is_first_read_limits_v<ARGS...>, int> = 0>
DataView<T> deserializeFromFile(
        std::string_view fileName, ArrayPreallocation maxArrayPrealloc, ARGS&&... arguments)
{
    const BitBuffer bitBuffer = readBufferFromFile(fileName);
    return deserialize<T>(bitBuffer, maxArrayPrealloc, std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes given file contents to DataView with Zserio object with the given read limits.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     std::string_view fileName("FileName.bin");
 *     SomeZserioObject objectData;
 *     zserio::serializeToFile(objectData, fileName);
 *     zserio::ReadLimits readLimits;
 *     readLimits.setMemoryLimit(256 * 1024 * 1024);
 *     zserio::DataView<SomeZserioObject> objectDataView = zserio::deserializeFromFile<SomeZserioObject>(
 *             fileName, zserio::ArrayPreallocation(1024*1024), readLimits);
 * \endcode
 *
 * \note Please note that BitBuffer is always allocated using 'std::allocator<uint8_t>'.
 *
 * \param fileName File to use.
 * \param maxArrayPrealloc Maximum initial array allocation.
 * \param readLimits Limits which bound the memory created while reading.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return View of Zserio object created from the given file.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename... ARGS>
DataView<T> deserializeFromFile(std::string_view fileName, ArrayPreallocation maxArrayPrealloc,
        const ReadLimits& readLimits, ARGS&&... arguments)
{
    const BitBuffer bitBuffer = readBufferFromFile(fileName);
    return deserialize<T>(bitBuffer, maxArrayPrealloc, readLimits, std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes given file contents to DataView with Zserio object with the given read limits.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     std::string_view fileName("FileName.bin");
 *     SomeZserioObject objectData;
 *     zserio::serializeToFile(objectData, fileName);
 *     zserio::ReadLimits readLimits;
 *     readLimits.setMemoryLimit(256 * 1024 * 1024);
 *     zserio::DataView<SomeZserioObject> objectDataView =
 *             zserio::deserializeFromFile<SomeZserioObject>(fileName, readLimits);
 * \endcode
 *
 * \note Please note that BitBuffer is always allocated using 'std::allocator<uint8_t>'.
 *
 * \param fileName File to use.
 * \param readLimits Limits which bound the memory created while reading.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return View of Zserio object created from the given file.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename... ARGS>
DataView<T> deserializeFromFile(std::string_view fileName, const ReadLimits& readLimits, ARGS&&... arguments)
{
    return deserializeFromFile<T>(fileName, ArrayPreallocation(), readLimits, std::forward<ARGS>(arguments)...);
}

/**
 * Deserializes given file contents to DataView with Zserio object.
 *
 * Example:
 * \code{.cpp}
 *     #include <zserio/SerializeUtil.h>
 *
 *     std::string_view fileName("FileName.bin");
 *     SomeZserioObject objectData;
 *     zserio::serializeToFile(objectData, fileName);
 *     zserio::DataView<SomeZserioObject> objectDataView = zserio::deserializeFromFile(fileName);
 * \endcode
 *
 * \note Please note that BitBuffer is always allocated using 'std::allocator<uint8_t>'.
 *
 * \param fileName File to use.
 * \param arguments All parameters in case of Zserio parameterized type.
 *
 * \return View of Zserio object created from the given file.
 *
 * \throw CppRuntimeException When deserialization fails.
 */
template <typename T, typename... ARGS,
        std::enable_if_t<!is_first_array_preallocation_v<ARGS...> && !is_first_read_limits_v<ARGS...>, int> = 0>
DataView<T> deserializeFromFile(std::string_view fileName, ARGS&&... arguments)
{
    return deserializeFromFile<T>(fileName, ArrayPreallocation(), std::forward<ARGS>(arguments)...);
}

} // namespace zserio

#endif // ZSERIO_SERIALIZE_UTIL_H_INC
