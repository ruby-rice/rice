# Overload Resolution

This document explains how Rice resolves C++ method and constructor overloads when called from Ruby.

## Overview

When a C++ class has multiple methods with the same name but different parameter types (overloads), Rice must determine which one to call based on the Ruby arguments provided. Rice uses a numeric scoring system where each overload receives a score from 0.0 to 1.0, and the highest-scoring overload is selected:

```mermaid
flowchart LR
    request["foo(42)"] --> a["foo(int)"] --> sa["0.49"]
    request --> b["foo(double)"] --> sb["0.42"]
    request --> c["foo(std::string)"] --> sc["0.0"]
    sa --> best["Call foo(int)"]

    class request ruby
    class sa,sb,sc rice
    class a,b,c,best cpp
    classDef ruby fill:#FFF6E0,stroke:#D9A032,color:#74500B
    classDef rice fill:#FDEDEE,stroke:#D9666B,color:#8A2328
    classDef cpp fill:#EAF2FC,stroke:#5B8FD6,color:#234B82
```

If a method is not overloaded, then there is nothing to choose from and Rice skips scoring.

## Scoring Constants

The scoring system is defined in `rice/detail/from_ruby.hpp`:

```cpp
struct Convertible
{
  static constexpr double Exact = 1.0;           // Perfect type match
  static constexpr double None = 0.0;            // Cannot convert
  static constexpr double IntToFloat = 0.5;      // Penalty for int to float conversion
  static constexpr double SignedToUnsigned = 0.5;// Penalty for signed to unsigned (can't represent negatives)
  static constexpr double FloatToInt = 0.5;      // Penalty for float to int conversion
  static constexpr double ConstMismatch = 0.99;  // Penalty for const mismatch
  static constexpr double RValueMismatch = 0.98; // Prefer borrowing wrapped objects over moving from them
  static constexpr double ManagedObject = 0.9;   // Prefer passing a smart pointer over passing the object it manages
};
```

## Precision Bits

Ruby numeric types have precision defined in terms of bits:

| Ruby Type               | Precision Bits  | Notes                       |
|-------------------------|-----------------|-----------------------------|
| Integer (Fixnum)        | 63              | Same as C++ long long       |
| Integer (Bignum)        | Actual size     | Number of bits in the value |
| Float                   | 53              | Same as C++ double mantissa |

C++ types use `std::numeric_limits<T>::digits`:

| C++ Type           | Precision Bits |
|--------------------|----------------|
| char               | 7              |
| signed char        | 7              |
| unsigned char      | 8              |
| short              | 15             |
| unsigned short     | 16             |
| int                | 31             |
| unsigned int       | 32             |
| long               | 31 or 63*      |
| unsigned long      | 32 or 64*      |
| long long          | 63             |
| unsigned long long | 64             |
| float              | 24 (mantissa)  |
| double             | 53 (mantissa)  |

\* Platform dependent

## Same-Domain Conversions

When converting within the same numeric domain (integer-to-integer or float-to-float):

**Widening conversion (target >= source bits):** Score = 1.0

**Narrowing conversion (target < source bits):** Score = targetBits / sourceBits

A Ruby integer that is too large to be a Fixnum cannot be narrowed to an integer type, so in that case the score is 0.0.

Example: Ruby Integer (63 bits) to C++ short (15 bits)
```
Score = 15 / 63 = 0.238
```

### Signed to Unsigned

When converting a Ruby Integer (which is signed) to an unsigned C++ type, a penalty is applied because unsigned types cannot represent negative values:

```
Score = precisionScore * SignedToUnsigned
      = precisionScore * 0.5
```

Example: Ruby Integer (63 bits) to C++ unsigned int (32 bits)
```
precisionScore = 32 / 63 = 0.508
Score = 0.508 * 0.5 = 0.254
```

This ensures signed types are preferred over unsigned types. For example, given overloads `foo(int)` and `foo(unsigned int)`:

| Overload          | Score  | Calculation |
|-------------------|--------|-------------|
| foo(int)          | 0.49   | 31/63       |
| foo(unsigned int) | 0.25   | 32/63 × 0.5 |

Result: `foo(int)` is selected.

## Cross-Domain Conversions

### Integer to Float

When converting a Ruby Integer to a C++ float type, the score combines precision loss with a domain-change penalty:

```
Score = precisionScore * IntToFloat
      = precisionScore * 0.5
```

Example: Ruby Integer (63 bits) to C++ double (53 bits)
```
precisionScore = min(63, 53) / 63 = 53/63 = 0.841
Score = 0.841 * 0.5 = 0.42
```

Example: Ruby Integer (63 bits) to C++ float (24 bits)
```
precisionScore = min(63, 24) / 63 = 24/63 = 0.381
Score = 0.381 * 0.5 = 0.19
```

### Float to Integer

When converting a Ruby Float to a C++ integer type, a penalty is applied because the fractional part is lost:

```
Score = precisionScore * FloatToInt
      = precisionScore * 0.5
```

Example: Ruby Float (53 bits) to C++ int (31 bits)
```
precisionScore = 31 / 53 = 0.585
Score = 0.585 * 0.5 = 0.292
```

Example: Ruby Float (53 bits) to C++ long long (63 bits)
```
precisionScore = 53 / 53 = 1.0 (capped, since 63 >= 53)
Score = 1.0 * 0.5 = 0.5
```

## Type Mapping Reference

The following table shows conversion scores for all Ruby-to-C++ type combinations, with the underlying calculations.

| C++ Type           | Bits | True | False | Nil | String |     Integer      |      Float       |
|--------------------|:----:|:----:|:-----:|:---:|:------:|:----------------:|:----------------:|
| bool               |  -   | 1.0  |  1.0  | 1.0 |        |                  |                  |
| char               |  7   |      |       |     |  1.0   |   0.11 = 7/63    | 0.07 = 7/53×0.5  |
| signed char        |  7   |      |       |     |  1.0   |   0.11 = 7/63    | 0.07 = 7/53×0.5  |
| unsigned char      |  8   |      |       |     |  1.0   | 0.06 = 8/63×0.5  | 0.08 = 8/53×0.5  |
| short              | 15   |      |       |     |        |   0.24 = 15/63   | 0.14 = 15/53×0.5 |
| unsigned short     | 16   |      |       |     |        | 0.13 = 16/63×0.5 | 0.15 = 16/53×0.5 |
| int                | 31   |      |       |     |        |   0.49 = 31/63   | 0.29 = 31/53×0.5 |
| unsigned int       | 32   |      |       |     |        | 0.25 = 32/63×0.5 | 0.30 = 32/53×0.5 |
| long*              | 31   |      |       |     |        |   0.49 = 31/63   | 0.29 = 31/53×0.5 |
| unsigned long*     | 32   |      |       |     |        | 0.25 = 32/63×0.5 | 0.30 = 32/53×0.5 |
| long long          | 63   |      |       |     |        |   1.0 = 63/63    |  0.50 = 1.0×0.5  |
| unsigned long long | 64   |      |       |     |        |  0.50 = 1.0×0.5  |  0.50 = 1.0×0.5  |
| float              | 24   |      |       |     |        | 0.19 = 24/63×0.5 |   0.45 = 24/53   |
| double             | 53   |      |       |     |        | 0.42 = 53/63×0.5 |   1.0 = 53/53    |

\* `long` is platform-dependent. The table shows Windows. On 64-bit Linux and macOS, `long` has 63 bits and `unsigned long` has 64 bits.

**Score formulas:**
- **Integer → signed integer**: `targetBits / 63` (narrowing) or `1.0` (widening)
- **Integer → unsigned integer**: `(targetBits / 63) × 0.5` (SignedToUnsigned penalty)
- **Integer → float**: `min(targetBits, 63) / 63 × 0.5` (IntToFloat penalty)
- **Float → integer**: `min(targetBits, 53) / 53 × 0.5` (FloatToInt penalty)
- **Float → float**: `targetBits / 53` (narrowing) or `1.0` (widening)

## Default Parameters

When an overload has default parameters and the caller does not provide all arguments, a small penalty is applied for each default used:

```
parameterMatch = 0.99 ^ defaultCount
```

This ensures that overloads that exactly match the argument count are preferred over those that rely on defaults.

## Final Score Calculation

The final score for an overload is:

```
finalScore = minParameterScore * parameterMatch
```

Where:
- `minParameterScore` is the minimum score across all passed arguments
- `parameterMatch` is the penalty for default parameters (0.99 per default)

Using the minimum ensures that one bad match cannot be hidden by good matches elsewhere.

The diagram below shows how Rice scores one overload:

```mermaid
flowchart TD
    start["Overload"] --> many{"Too many arguments?"}
    many -- yes --> zero["Score = 0.0"]
    many -- no --> missing{"Is a parameter without a default value missing?"}
    missing -- yes --> zero
    missing -- no --> scores["Score each argument that was passed"]
    scores --> min["Take the lowest score"]
    min --> defaults["Multiply by 0.99 for each default value that is used"]
    defaults --> final["Final score"]

    class start cpp
    class zero,scores,min,defaults,final rice
    classDef ruby fill:#FFF6E0,stroke:#D9A032,color:#74500B
    classDef rice fill:#FDEDEE,stroke:#D9666B,color:#8A2328
    classDef cpp fill:#EAF2FC,stroke:#5B8FD6,color:#234B82
```

## Const Correctness

When a Ruby-wrapped C++ object is passed as an argument:

- Passing a const object to a non-const parameter: Score = 0.0 (not allowed)
- Passing a non-const object to a const parameter: Score *= 0.99 (small penalty)
- Matching constness: No penalty

## Rvalue References For Wrapped Objects

Rice distinguishes between:

- Ruby values that are converted into temporary C++ objects during argument conversion
- Ruby objects that already wrap a live C++ object (`RUBY_T_DATA`)

For wrapped objects, Rice prefers borrowing overloads over rvalue-reference overloads:

- Passing a wrapped object to `T&`: Score = 1.0 when constness matches
- Passing a wrapped object to `const T&`: Score = 0.99 when the wrapped object is non-const
- Passing a wrapped object to `T&&`: Score = 0.98

This rule exists because moving from an already wrapped C++ object is usually surprising from Ruby. The
Ruby object remains live after the call, so choosing `T&&` over `const T&` can leave the original object in
a moved-from state.

Example:

```cpp
Consumer(const Source&);
Consumer(Source&&);
```

Called from Ruby as:

```ruby
source = Source.new
consumer = Consumer.new(source)
```

Rice will prefer `Consumer(const Source&)` over `Consumer(Source&&)` because `source` already wraps a live
C++ object and should be borrowed rather than consumed.

```mermaid
flowchart TD
    wrapped["Wrapped Ruby object"] --> const{"Is it const, and the parameter is not?"}
    const -- yes --> none["0.0"]
    const -- no --> rvalue{"Is the parameter T&&?"}
    rvalue -- yes --> r["0.98"]
    rvalue -- no --> mismatch{"Is the parameter const, but the object is not?"}
    mismatch -- yes --> c["0.99"]
    mismatch -- no --> exact["1.0"]

    class wrapped ruby
    class none,r,c,exact rice
    classDef ruby fill:#FFF6E0,stroke:#D9A032,color:#74500B
    classDef rice fill:#FDEDEE,stroke:#D9666B,color:#8A2328
    classDef cpp fill:#EAF2FC,stroke:#5B8FD6,color:#234B82
```

This penalty only applies to wrapped Ruby objects. If there is no borrowing overload available, `T&&`
overloads remain callable, which allows move-only constructor and method parameters to continue working.

## Resolution Process

The resolution happens in `rice/detail/Native.ipp`:

1. `Native::resolve()` is called when Ruby invokes a method or constructor
2. For each registered overload, `Native::matches()` computes a score
3. Overloads are sorted by score (highest first)
4. The highest-scoring overload is selected
5. If no overload scores above 0.0, an error is raised

See [Method Binding](method_binding.md#method-resolution) for a diagram of the entire process.

## Examples

### Example 1: Exact Match vs Type Conversion

Given these C++ overloads:
```cpp
void foo(int x);
void foo(double x);
```

Called with Ruby Integer `foo(42)`:

| Overload | Parameter Score | Final Score |
|----------|-----------------|-------------|
| foo(int) | 0.49 (31/63) | 0.49 |
| foo(double) | 0.42 (int to float) | 0.42 |

Result: `foo(int)` is selected.

Called with Ruby Float `foo(3.14)`:

| Overload | Parameter Score | Final Score |
|----------|-----------------|-------------|
| foo(int) | 0.29 (float to int) | 0.29 |
| foo(double) | 1.0 (exact) | 1.0 |

Result: `foo(double)` is selected.

### Example 2: Default Parameters

Given these C++ overloads:
```cpp
void bar(int x);
void bar(int x, int y = 0);
```

Called with `bar(1)`:

| Overload | Min Score | Param Match | Final Score |
|----------|-----------|-------------|-------------|
| bar(int) | 0.49 | 1.0 | 0.49 |
| bar(int, int=0) | 0.49 | 0.99 | 0.487 |

Result: `bar(int)` is selected because it has no defaults.

Called with `bar(1, 2)`:

| Overload | Min Score | Param Match | Final Score |
|----------|-----------|-------------|-------------|
| bar(int) | N/A | N/A | 0.0 (too many args) |
| bar(int, int=0) | 0.49 | 1.0 | 0.49 |

Result: `bar(int, int=0)` is selected.

### Example 3: Precision-Based Selection

Given these C++ overloads:
```cpp
void baz(short x);
void baz(long long x);
```

Called with Ruby Integer `baz(1)`:

| Overload | Parameter Score | Final Score |
|----------|-----------------|-------------|
| baz(short) | 15/63 = 0.238 | 0.238 |
| baz(long long) | 63/63 = 1.0 | 1.0 |

Result: `baz(long long)` is selected because it can hold the full precision.

### Example 4: Mixed Arguments

Given these C++ overloads:
```cpp
void qux(int a, double b);
void qux(double a, int b);
```

Called with `qux(1, 2.0)` (Integer, Float):

| Overload | Scores | Min Score | Final |
|----------|--------|-----------|-------|
| qux(int, double) | 0.49, 1.0 | 0.49 | 0.49 |
| qux(double, int) | 0.42, 0.29 | 0.29 | 0.29 |

Result: `qux(int, double)` is selected.

Called with `qux(1.0, 2)` (Float, Integer):

| Overload | Scores | Min Score | Final |
|----------|--------|-----------|-------|
| qux(int, double) | 0.29, 0.42 | 0.29 | 0.29 |
| qux(double, int) | 1.0, 0.49 | 0.49 | 0.49 |

Result: `qux(double, int)` is selected.

### Example 5: Const Correctness

Given these C++ overloads:
```cpp
void process(MyClass& obj);
void process(const MyClass& obj);
```

Called with a non-const Ruby-wrapped MyClass:

| Overload | Score |
|----------|-------|
| process(MyClass&) | 1.0 |
| process(const MyClass&) | 0.99 |

Result: `process(MyClass&)` is selected.

Called with a const Ruby-wrapped MyClass:

| Overload | Score |
|----------|-------|
| process(MyClass&) | 0.0 (not allowed) |
| process(const MyClass&) | 1.0 |

Result: `process(const MyClass&)` is selected.

## Key Files

- `rice/detail/from_ruby.hpp` - Defines Convertible constants
- `rice/detail/from_ruby.ipp` - Implements rubyPrecisionBits(), precisionScore(), and FromRubyFundamental
- `rice/detail/Native.hpp` - Defines Resolved struct and Native class
- `rice/detail/Native.ipp` - Implements resolve(), matches(), and matchParameters()
- `rice/detail/Parameter.hpp` - Defines Parameter class
- `rice/detail/Parameter.ipp` - Implements Parameter::matches()

## See Also

- `test/test_Overloads.cpp` - Test cases for overload resolution
