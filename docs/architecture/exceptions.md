# Exceptions

C++ exceptions and Ruby exceptions do not know about each other. C++ unwinds the stack and runs destructors. Ruby uses `longjmp`, which jumps over C++ stack frames without running their destructors. If either one passes through the other language's code, then the program can crash or leak memory.

Rice puts a guard at every place where execution moves from one language to the other:

```mermaid
flowchart LR
    ruby["Ruby code"] -- "calls C++" --> cppProtect["detail::cpp_protect<br/>catches C++ exceptions"] --> cpp["C++ code"]
    cpp -- "calls Ruby" --> protect["detail::protect<br/>catches Ruby exceptions"] --> ruby2["Ruby code"]

    class ruby,ruby2 ruby
    class cppProtect,protect rice
    class cpp cpp
    classDef ruby fill:#B3282D,stroke:#7A1B1F,color:#fff
    classDef rice fill:#546E7A,stroke:#37474F,color:#fff
    classDef cpp fill:#00599C,stroke:#003B66,color:#fff
```

## From C++ to Ruby

Ruby calls `Native::resolve`, which runs everything inside `detail::cpp_protect`. It catches all C++ exceptions, calls the [exception handler](../bindings/exceptions.md#custom-handlers) and then raises a Ruby exception:

```mermaid
sequenceDiagram
    participant Ruby as Ruby code
    participant Protect as cpp_protect
    participant Cpp as C++ method

    Ruby->>Protect: obj.process(42)
    Protect->>Cpp: process(42)
    Cpp--xProtect: throw std::out_of_range
    Note over Protect: Destructors have run
    Note over Protect: Create an IndexError
    Protect--xRuby: rb_exc_raise
```

The order is important. Raising a Ruby exception uses `longjmp`, so Rice first leaves the `catch` block. By then every C++ object, including the C++ exception, has been destroyed.

For the same reason C++ code should never call `rb_raise`. Throw a `Rice::Exception` instead.

## From Ruby to C++

When C++ calls Ruby, the Ruby code can raise an exception or use `throw` or `break`. `detail::protect` uses `rb_protect` to catch all of them, and throws a C++ exception instead:

```mermaid
flowchart TD
    request["detail::protect(rb_funcall, ...)"] --> run["rb_protect calls the Ruby function"]
    run --> what{"What happened?"}
    what -- "returned" --> value["Return the result"]
    what -- "raised an exception" --> exception["throw Rice::Exception<br/>holds the Ruby exception"]
    what -- "throw, break, etc." --> jump["throw Rice::JumpException<br/>holds the jump tag"]
    what -- "C++ exception" --> rethrow["Rethrow the same C++ exception"]

    class request cpp
    class run,value,exception,jump,rethrow rice
    classDef ruby fill:#B3282D,stroke:#7A1B1F,color:#fff
    classDef rice fill:#546E7A,stroke:#37474F,color:#fff
    classDef cpp fill:#00599C,stroke:#003B66,color:#fff
```

Both `Rice::Exception` and `Rice::JumpException` are normal C++ exceptions, so you can catch them. If you do not, then they reach `cpp_protect`, which raises the original Ruby exception or continues the original jump.

## Crossing Several Times

Calls can be nested. For example, Ruby can call a C++ method that yields to a Ruby block. If the block raises an exception then it is converted at each boundary, and the Ruby code that made the first call sees the original exception:

```mermaid
sequenceDiagram
    participant Ruby as Ruby code
    participant CP as cpp_protect
    participant Cpp as C++ method
    participant P as protect
    participant Block as Ruby block

    Ruby->>CP: container.each { raise "oops" }
    CP->>Cpp: each
    Cpp->>P: protect(rb_yield, element)
    P->>Block: yield
    Block--xP: RuntimeError "oops"
    P--xCpp: throw Rice::Exception
    Note over Cpp: Destructors run
    Cpp--xCP: Rice::Exception
    CP--xRuby: RuntimeError "oops"
```

## See Also

- [Exceptions](../bindings/exceptions.md) - How C++ exceptions map to Ruby exceptions, and how to add your own handler
- [Method Binding](method_binding.md) - Where `cpp_protect` is used when calling methods
