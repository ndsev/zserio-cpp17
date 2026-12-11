[![](https://github.com/ndsev/zserio-cpp17/actions/workflows/build_linux.yml/badge.svg)](https://github.com/ndsev/zserio-cpp17/actions/workflows/build_linux.yml)
[![](https://github.com/ndsev/zserio-cpp17/actions/workflows/build_windows.yml/badge.svg)](https://github.com/ndsev/zserio-cpp17/actions/workflows/build_windows.yml)
[![runtime - doc](https://img.shields.io/badge/runtime-doc-2ea44f?logo=c%2B%2B)](https://ndsev.github.io/zserio-cpp17/doc/runtime/latest)
[![](https://img.shields.io/endpoint?url=https://ndsev.github.io/zserio-cpp17/doc/runtime/latest/coverage/clang-18/coverage_github_badge.json)](https://ndsev.github.io/zserio-cpp17/doc/runtime/latest/coverage/clang-18)
[![](https://sonarcloud.io/api/project_badges/measure?project=ndsev_zserio-cpp17&metric=alert_status)](https://sonarcloud.io/summary/new_code?id=ndsev_zserio-cpp17)

# C++17 Extension

This extension implements a C++17 generator for [Zserio](https://zserio.org).

## Motivation

[Zserio](https://zserio.org) already provides a [C++ generator](https://zserio.org/compiler/extensions/cpp/)
which uses the C++11 standard.

The user experience with the current [C++ generator](https://zserio.org/compiler/extensions/cpp/) has led
to new ideas and enhancements that could improve the usability of the generated code. Additionally,
as time flies, users have requested support for the more modern C++17 standard. However, such changes
to the generated code would break backward compatibility with existing user applications, which is undesirable.
Therefore, this brand new C++17 generator with an incompatible API has been developed.

## Advantages

The following two main features of a C++17 generator offer significant advantages over the current
[C++ generator](https://zserio.org/compiler/extensions/cpp/):

- Implementation of the Parameterized Types

  New C++17 generator implements Zserio Structures, Choices, and Unions using a new Data View abstraction.
  This new abstraction naturally solves the implementation of Parameterized Types without the need for
  two-phase initialization or custom copy and move constructors.

- Implementation of the Templates

  New C++17 generator implements Zserio templates using C++ native templates. To distinguish which
  Zserio native type is used as a template argument (e.g. Zserio `bit:5` and `bit:7` types are stored in the
  same C++ `uint8_t` type), this approach also involves implementing dedicated C++ Zserio types for all Zserio
  built-in types within the C++ runtime library.

## Supported Platforms

Zserio C++17 generator supports the following platforms:

- 64-bit Linux
- 32-bit Linux
- 64-bit Windows

## Supported Compilers

Zserio C++17 generator supports the following C++ compilers:

- g++ 11.4.0
- clang 14.0.0
- clang 18.1.3
- MinGW 11.2.0
- MSVC 2022

Although newer C++ compilers are not tested, they should work as well as long as they are backward compatible.

## Documentation

The [Design Document](doc/Cpp17Design.md) acts as the primary source of information about the C++17 generator design.

The [Command Line Parameters](#command-line-parameters) section lists command line parameters related to the C++17 generator.

The [Generated Code Gotchas](#generated-code-gotchas) section outlines the counter-intuitive behaviors in the
generated code that might frequently trick people into making mistakes.

The [Out of Memory Allocation Errors](#out-of-memory-allocation-errors) section talks about checks for invalid
array size values.

The [Read Limits](#read-limits) section describes the limits for the memory which reading arrays can create and
for the nesting depth of recursive types.

The [Division in Expressions](#division-in-expressions) section explains how the generated code checks integer
division and modulo by values which are read from the data.

The [Size of Written Data](#size-of-written-data) section describes the largest values and objects which can
be written.

The [How to Use the Development Build](#how-to-use-the-development-build) section outlines the procedure for
using the latest C++17 generator via the current development build.

The [Compatibility with Zserio Core](#compatibility-with-zserio-core) section explains which Zserio core release
loads which C++17 generator release.

### Command Line Parameters

```
java -jar zserio.jar
    [-cpp17 <output directory>]
    [-setCppAllocator <allocator>]
    [-setTopLevelPackage <package>]
    [-src <source directory>]
    [-withParsingInfoCode|-withoutParsingInfoCode]
    [-withSourcesAmalgamation|-withoutSourcesAmalgamation]
    [-withTypeInfoCode|-withoutTypeInfoCode]
    <input file>
```

**`-cpp17`**

Zserio will generate C++17 API into a given output directory.

**`-setCppAllocator`**

Sets the C++ allocator type to be used in generated code. Possible values: `std` (default), `pmr`, `ppmr`.

- `std` stands for `std::allocator` class implemented in standard C++ library.
- `pmr` stands for `std::pmr::polymorphic_allocator` class implemented in standard C++ library.
- `ppmr` stands for `zserio::pmr::PropagatingPolymorphicAllocator` class implemented in
Zserio C++ runtime library.

**`-setTopLevelPackage`**

Sets the top level namespace for generated C++ sources.

> Parameter `-setTopLevelPackage appl.Zserio` forces all generated C++ sources to be
> in the namespace `appl::Zserio`.

**`-src`**

Defines the root directory for the input file and all imported packages. If this option is missing, the default
value is the current working directory.

> If the source path is `C:\zserio` and the input file is `com\acme\foo.zs`, Zserio will try parsing
> `C:\zserio\com\acme\foo.zs`. If `foo.zs` contains the declaration `import com.acme.bar.*`, Zserio will
> try parsing `C:\zserio\com\acme\bar.zs`.

**`-withParsingInfoCode|-withoutParsingInfoCode`**

Enables/disables generation of parsing information code. The parsing information contains the bit position in the
parsed blob and the bit size of the Zserio data object. Once enabled you can query parsing information for a view
by calling `zserio::parsingInfo(View)`. By default it is disabled.

> [!WARNING]
> Note the returned parsing information object is valid only after the read operation! If the Zserio object
> has not been read the parsing info accessors will throw an exception. If the Zserio object has been changed
> after reading the parsing information will not be updated!

**`-withSourcesAmalgamation|-withoutSourcesAmalgamation`**

Enables/disables amalgamation of generated C++ sources. By default the code for each zserio object is placed in
one header and one source file. When amalgamation is enabled, C++ sources will be automatically amalgamated to
speed up C++ compilation time. C++ sources generated in different subdirectories will be amalgamated separately.
Thus, if amalgamation is enabled, each generated subdirectory will contain only one C++ source module.

**`-withTypeInfoCode|-withoutTypeInfoCode`**

Enables/disables generation of type information code together with reflection code. By default is disabled.

### Generated Code Gotchas

#### View Class Declaration

As written in the [Design Document](doc/Cpp17Design.md), C++17 separates generated classes into `Data` and
`View` parts.

Data Class:

* Contains only fields (the raw data).
* Not lightweight (owns the data); typically passed by reference.
* Named directly after the Zserio entity.

View Class:

* Read-only and lightweight; designed to be passed by value.
* Stores a const reference to the `Data` class, accessible via zserioData().
* Contains getters, inner helper classes, and convenient type aliases.
* Acts as a specialization of the `zserio::View<T>` class; for convenience, it can also be accessed
  via the `Data::View` alias.

The I/O methods are put in the `ObjectTraits` specialization. Both classes implement comparison / relational
operators and specialize `std::hash`.

In most cases accessing the View through `zserio::View<Data>` or `Data::View` is equivalent. But in case
you write a generic code with `Data` class template deduction prefer to use `zserio::View` specialization.

Example:

```c++
// preferred way
template <typename Data>
void printNameWithDeduction(zserio::View<Data> view)
{
    std::cout << view.name() << std::endl;
}

// alternate way
template <typename Data>
void printNameWithoutDeduction(typename Data::View view)
{
    std::cout << view.name() << std::endl;
}

// now according to C++ rules one can call printName as below
MyGeneratedStruct data;
MyGeneratedStruct::View view(data);

printNameWithDeduction(view); // template parameter deduction works
printNameWithoutDeduction<MyGeneratedStruct>(view); // needs to spell the type to work
```

### Out of Memory Allocation Errors

Zserio tries to prevent out of memory allocation errors which could happen when stored array sizes contain
invalid values. For array elements with fixed bitsize the array size is compared against remaining buffer
bit size. Then for all kinds of arrays the initial array allocations is checked against maximum allowed value
`maxArrayPrealloc`. This value can be configured in the
[`zserio::BitStreamReader`](https://ndsev.github.io/zserio-cpp17/doc/runtime/latest/classzserio_1_1BitStreamReader.html)
constructor or passed directly to
[`zserio::deserialize()`](https://ndsev.github.io/zserio-cpp17/doc/runtime/latest/SerializeUtil_8h.html) functions.

In addition, each reader limits how much memory reading arrays can create, see [Read Limits](#read-limits).

Please note that even with this check C++17 Extension cannot always guarantee data validity if the incoming stream is
corrupted. We recommend using checksums at the application level to defend against invalid data input.

> [!CAUTION]
The `maxArrayPrealloc` is set to 128KB by default to ensure protection in all cases. If stored array elements exceed
this limit the array will be reallocated but this can have an effect on the overall performance, so please don't forget
to choose a suitable limit for your application!

### Read Limits

Each reader limits how much memory reading arrays can create and the nesting depth of recursive types that it
reads.

Before the first element of any array is read, the reader charges the number of elements multiplied by the size
of one element in memory against its memory limit. A read which would exceed the limit throws
`zserio::CppRuntimeException` with the message "BitStreamReader: Memory limit exceeded while reading an array!".

A type is recursive when it contains a field of its own type; such a field is optional or an array. The
generated code reads such data by nested calls, one per level, which use the stack. Each read of a recursive
field enters one nesting level, an optional field when it is present, an array also when it is empty. A read
which would exceed the maximum depth throws `zserio::CppRuntimeException` with the message "BitStreamReader:
Depth limit exceeded while reading a recursive type!". Schemas without recursive types are not affected.

A chain of n values nested in one another therefore needs n levels through an optional field and n + 1 levels
through an array, because the innermost, empty array counts as well. Valid data nested deeper than the maximum
depth is refused, also data which earlier versions of Zserio C++17 read. To read such data, raise the maximum
depth by `setMaxDepth()` or, for the whole build, by `ZSERIO_READ_MAX_DEPTH` (see below).

By default, the memory limit is the larger of 64 MiB and 1024 times the size of the read buffer and the
maximum depth is 256 levels. Both can be set by
[`zserio::ReadLimits`](https://ndsev.github.io/zserio-cpp17/doc/runtime/latest/classzserio_1_1ReadLimits.html),
which is accepted by the
[`zserio::BitStreamReader`](https://ndsev.github.io/zserio-cpp17/doc/runtime/latest/classzserio_1_1BitStreamReader.html)
constructors after `zserio::ArrayPreallocation` and by the
[`zserio::deserialize()`](https://ndsev.github.io/zserio-cpp17/doc/runtime/latest/SerializeUtil_8h.html) functions,
after `zserio::ArrayPreallocation` when both are given:

```c++
zserio::ReadLimits readLimits;
readLimits.setMemoryLimit(256 * 1024 * 1024); // fixed limit in bytes
// readLimits.setMemoryLimit(zserio::ReadLimits::UNLIMITED); // only UNLIMITED switches the limit off
readLimits.setMaxDepth(1024); // maximum nesting depth of recursive types
// readLimits.setMaxDepth(zserio::ReadLimits::UNLIMITED); // only UNLIMITED switches the limit off

zserio::BitStreamReader reader(buffer, zserio::ArrayPreallocation(), readLimits);
zserio::DataView<SomeZserioObject> dataView = zserio::deserialize<SomeZserioObject>(bitBuffer, readLimits);
zserio::View<SomeZserioObject> view = zserio::deserialize(bitBuffer, readLimits, someZserioObjectData);
```

The default grows with the size of the input, and the size of the input is chosen by the sender: a sender of
a 1 MiB message can still make a reader create about 1 GiB. A service which accepts large messages from peers
it does not fully trust should therefore set a fixed limit which fits its own data.

The limit belongs to one reader, and every reader starts with the whole limit. Each row of a SQLite table and
each message of a service or pubsub is read by its own reader, so each of them gets the limit again, and the
memory of all rows or messages which an application keeps adds up. The generated code creates these readers
itself with the default limits; to lower what they may create, set lower defaults by the definitions below
when the runtime library is built. An application which knows its data should set a fixed limit for its own
reads, for example derived from the size of the buffer it reads:

```c++
// memoryPerInputByte: the most memory per byte of input which the application's own data need
zserio::ReadLimits readLimits;
readLimits.setMemoryLimit(memoryPerInputByte * static_cast<uint64_t>(bitBuffer.getByteSize()));
zserio::DataView<SomeZserioObject> dataView = zserio::deserialize<SomeZserioObject>(bitBuffer, readLimits);
```

The defaults are compiled into the Zserio C++17 runtime library. They can be set by the following definitions
when the runtime library is built; other translation units do not need them and are not affected by them. The
defaults apply to readers which the generated code creates itself (SQLite tables, services and pubsub) as well:

| Definition | Default | Meaning |
| ---------- | ------- | ------- |
| `ZSERIO_READ_MEMORY_LIMIT_MIN` | `64 * 1024 * 1024` | Minimum memory limit in bytes |
| `ZSERIO_READ_MEMORY_LIMIT_FACTOR` | `1024` | Memory limit as a multiple of the read buffer size |
| `ZSERIO_READ_MAX_DEPTH` | `256` | Maximum nesting depth of recursive types |

When the runtime library is built as a shared library with MSVC on Windows
(`ZSERIO_CPP17_RUNTIME_BUILD_SHARED_LIBS`), the defaults are exported from the DLL. Code that links it through
the CMake target `ZserioCpp17Runtime` gets the needed definition automatically; code built without that target
has to define `ZSERIO_CPP17_RUNTIME_SHARED`, otherwise linking fails with unresolved symbols for
`zserio::ReadLimits::DEFAULT_MEMORY_LIMIT_MIN`, `DEFAULT_MEMORY_LIMIT_FACTOR` and `DEFAULT_MAX_DEPTH`. MinGW
needs nothing, its linker exports and imports them by itself.

The default limit is the larger of the minimum and of the factor times the size of the read buffer, so a value
of 0 makes its part zero and both values 0 give a limit of 0 bytes. A value of -1 in either definition switches
the memory limit off (`zserio::ReadLimits::UNLIMITED`). Any other negative value is ignored and the built-in
default applies.

`ZSERIO_READ_MAX_DEPTH` is the maximum number of levels; 0 is a limit of 0 levels, which allows no recursive
field to be read, and -1 switches the depth limit off. Any other value is ignored and the built-in default of
256 levels applies.

Please note that the limit bounds how far reading can grow; it is not a budget of the memory really used. The
charged amount is an estimate: only the size of an element itself (`sizeof`) is charged, so elements which own
heap memory, such as choices and unions, use more than they are charged, by a factor which depends on the
schema. While an array grows, its old and its new memory also exist at the same time. One reader charges every
array it reads, also when the same data are read again after the bit position was set back.

The JSON reader applies the same maximum depth when it creates the value of a recursive field;
[`zserio::JsonReader`](https://ndsev.github.io/zserio-cpp17/doc/runtime/latest/classzserio_1_1BasicJsonReader.html)
accepts `zserio::ReadLimits` after its allocator. A JSON input which is nested deeper throws
`zserio::CppRuntimeException` with the message
"ZserioTreeCreator: Depth limit exceeded while creating a recursive type!". The JSON reader uses only the maximum
depth of the `zserio::ReadLimits` it is given; it does not apply the memory limit.

The maximum depth limits levels, it is not a bound on the stack. The generated code reads each value in place,
and a recursive optional field and the elements of an array are held on the heap, so one level costs the frames
of the calls between two levels: the generated read function of the type, which reads all its fields, and the
array read for a recursive array. A packed array also holds the packing context of its element type on the
stack, which grows with the number of packable fields of that type. The stack which a read needs therefore
grows with the type, and also with the compiler and its settings. Applications which read on threads with a
small stack, or which read large recursive types, should lower the maximum depth, by `setMaxDepth()` for their
own readers and by `ZSERIO_READ_MAX_DEPTH` for the readers which the generated code creates. The cost of one
level for an application's own types and toolchain can be measured, for example by `-fstack-usage` or by the
stack high-water mark of a read.

For comparison, small test types needed between 64 and 144 bytes of stack per level in an optimized build
(`-O3`) and between 288 and 368 bytes in a debug build (`-O0`), measured with Clang 20 on arm64. These figures
hold for small types only.

### Division in Expressions

Expressions of a schema can divide by, or take the modulo by, values which are read from the data, for example
in array lengths, conditions of optional fields, constraints, parameters and lengths of dynamic bit fields.
Where such an integer division or modulo can divide by a value from the data, the generated code calls
`zserio::detail::checkedDivide()` or `zserio::detail::checkedModulo()` from `zserio/CheckedDivision.h` instead
of the plain operator. A divisor of zero throws `zserio::CppRuntimeException` with the message "Division by
zero in an expression!" or "Modulo by zero in an expression!". A signed division or modulo of the most negative
value by minus one throws `zserio::CppRuntimeException` with the message "Overflow of a signed division in an
expression!" or "Overflow of a signed modulo in an expression!". Both cases are undefined behaviour of the
plain operators. All other results have the same type and value as the results of the plain operators.

A division or modulo keeps the plain operator when

- neither operand reads data, so it contains no field, parameter, function call or array index; such an
  expression stays a constant expression in `constexpr` constants and `case` labels, for example
  `TOTAL / (FLAG ? 2 : 4)` or `TOTAL / MINUS_ONE`, or
- the divisor is a single literal, a single constant whose definition is a single literal or such a
  constant, or `valueof` of a single enumeration item or bitmask value, and its value is neither zero nor
  minus one, for example `value / 4` or `value / ITEM_SIZE` with `const uint32 ITEM_SIZE = 4;`.

Every other integer division or modulo is checked, also when its divisor consists only of constants and its
dividend reads data, for example `value / (FLAG ? 2 : 4)`, `value / -2`, or `value / TOTAL_SIZE` with
`const uint32 TOTAL_SIZE = ITEM_SIZE * 2;`: the generated code evaluates such a definition in the arithmetic
of C++. Floating point division is not checked. The checked functions are `constexpr` as well.

With `-withTypeInfoCode`, the expression texts in the type information show the checked call where the
generated code calls it, for example `::zserio::detail::checkedDivide(total(), divisor())` instead of
`total() / divisor()`.

### Size of Written Data

The generated code and the runtime compute bit sizes in `zserio::BitSize`, which has 32 bits, so the bit size of
an object which is written must stay below 2^32 bits (512 MiB).

The bit size of a `string` or `bytes` value is computed in 64 bits. A value whose bit size does not fit into
`zserio::BitSize`, which is a value of about 512 MiB or more, throws `zserio::CppRuntimeException` with the
message "BitSizeOfCalculator: Bit size of a string or bytes value is out of range!".

`zserio::BitStreamWriter` checks the end of every `string`, `bytes` and `extern` value which it writes at a
byte-aligned position before it moves its bit position, so that the size of a large value cannot wrap around.
A value which does not fit into the buffer throws `zserio::BitStreamWriter::InsufficientCapacityException`, as
before. A bit position which would exceed the largest `size_t` value throws `zserio::CppRuntimeException` with
the message "BitStreamWriter: Bit position is out of range!".

### How to Use the Development Build

Download the latest Zserio bundle jar (together with Zserio runtime library) from the GitHub action artifacts
using the following steps:

- Go to the [Actions](https://github.com/ndsev/zserio-cpp17/actions) page
- Click on the latest Linux workflow
- Scroll down to the Artifacts
- Download `zserio-java8` artifact for Zserio bundle jar
- Alternatively, download `zserio-runtime-cpp` artifact for Zserio runtime library

Run the Zserio C++17 generator using the following steps:

- Unzip `zserio-java8` to get `zserio.jar` binary
- Run the command `java -jar zserio.jar schema_name.zs -cpp17 output_directory_name`

### Compatibility with Zserio Core

Zserio core loads the C++17 generator only if both have the same major and minor version and Zserio core is not
older than the version the generator expects. Otherwise the generator is skipped with a warning and the `-cpp17` option is not available. Therefore,
each Zserio core release which changes the major or minor version needs a matching C++17 generator release.

The CI builds and tests the C++17 generator against the newest Zserio core release and fails if this release
would not load the generator. To build against a different Zserio core release locally, set the
`ZSERIO_CORE_VERSION` environment variable, e.g. `ZSERIO_CORE_VERSION=2.19.0 scripts/build.sh cpp zserio`.

## Security

Found a vulnerability? Please report it privately as described in the [Security Policy](SECURITY.md).
