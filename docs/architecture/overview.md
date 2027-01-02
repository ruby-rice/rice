# Overview

Rice is a header-only C++ library that bridges Ruby and C++ using template metaprogramming. This section explains the key architectural concepts that make Rice work.

## Core Design Principles

**Header-Only**
  Rice requires no compilation—just include the headers. All implementation is in `.hpp` and `.ipp` files.

**Template Metaprogramming**
  Rice uses C++ templates to automatically deduce types at compile time, eliminating boilerplate code.

**Type Safety**
  The C++ type system catches errors at compile time rather than runtime.

**Minimal Ruby C API Exposure**
  Rice wraps Ruby's C API (VALUE, rb_* functions) so users rarely interact with it directly.

## How the Pieces Fit Together

Rice does its work at two different times. When Ruby loads your extension, calls such as `define_class` and `define_method` describe your C++ code and store the descriptions in [registries](registries.md). Later, when Ruby code runs, Rice uses the registries to find and call the right C++ code.

```mermaid
flowchart LR
    subgraph load["When the extension loads"]
        direction TB
        init["Init_my_extension"] --> define["define_class<br/>define_method<br/>define_attr"]
    end

    subgraph registries["Registries"]
        direction TB
        types["TypeRegistry<br/>C++ type to Ruby class"]
        natives["NativeRegistry<br/>Ruby method to C++ code"]
        instances["InstanceRegistry<br/>C++ object to Ruby object"]
    end

    subgraph run["When Ruby code runs"]
        direction TB
        request["obj.process(42)"] --> resolve["Native::resolve"] --> method["MyClass::process"]
    end

    define --> types
    define --> natives
    resolve --> natives
    resolve --> instances

    class request ruby
    class define,types,natives,instances,resolve rice
    class init,method cpp
    classDef ruby fill:#B3282D,stroke:#7A1B1F,color:#fff
    classDef rice fill:#546E7A,stroke:#37474F,color:#fff
    classDef cpp fill:#00599C,stroke:#003B66,color:#fff
```

The diagrams in this section use the same colors: red for Ruby, gray for Rice and blue for your C++ code.

## Call Flow

The diagram below shows what happens when Ruby calls a C++ method:

```mermaid
sequenceDiagram
    participant Ruby as Ruby code
    participant Native as Native::resolve
    participant Registry as NativeRegistry
    participant From as From_Ruby#lt;T#gt;
    participant Cpp as C++ method
    participant To as To_Ruby#lt;T#gt;

    Ruby->>Native: obj.process(42)
    Native->>Registry: lookup(class, method)
    Registry-->>Native: one Native per overload
    Note over Native: Pick the overload that<br/>best matches the arguments
    Native->>From: convert(self) and convert(42)
    From-->>Native: C++ values
    Native->>Cpp: process(42)
    alt returns a value
        Cpp-->>Native: C++ result
        Native->>To: convert(result)
        To-->>Native: VALUE
        Native-->>Ruby: Ruby object
    else throws an exception
        Cpp--xNative: C++ exception
        Native--xRuby: Ruby exception
    end
```

See [Method Binding](method_binding.md) for the details of each step and [Exceptions](exceptions.md) for how exceptions get from one language to the other.

## Key Components

Rice is organized into several subsystems:

[Type Binding](type_binding.md)
  `Data_Type<T>` and `Wrapper<T>` - Binding C++ types to Ruby classes and managing object storage.

[Method Binding](method_binding.md)
  `Native` hierarchy - Binding C++ functions and methods to Ruby.

[Overload Resolution](overload_resolution.md)
  How Rice selects the correct C++ overload based on Ruby arguments using precision-based scoring.

[Types Overview](../types/overview.md)
  `From_Ruby<T>` and `To_Ruby<T>` - Converting values between languages.

[Registries](registries.md)
  Runtime tracking of types, methods, and instances.

[Exceptions](exceptions.md)
  Converting exceptions between C++ and Ruby.

[Enumerators](enumerators.md)
  Implementing Ruby-style iteration for C++ containers.

[Procs and Blocks](procs_and_blocks.md)
  Bridging Ruby procs/blocks and C++ function pointers.

[Incomplete Types](incomplete_types.md)
  Support for forward-declared types (PIMPL idiom, opaque handles).

[Smart Pointers](smart_pointers.md)
  How smart pointers are wrapped and how to support your own.

## Thread Safety

Rice itself is thread-safe for reading (method invocation). However:

- Type registration (`define_class`, `define_method`) should happen during extension initialization
- Ruby's Global VM Lock (GVL) applies to all Ruby-touching code
- Use `NoGVL` to release the GVL for long-running C++ operations (see [GVL](../bindings/gvl.md))
