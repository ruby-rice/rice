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
    classDef ruby fill:#FFF6E0,stroke:#D9A032,color:#74500B
    classDef rice fill:#FDEDEE,stroke:#D9666B,color:#8A2328
    classDef cpp fill:#EAF2FC,stroke:#5B8FD6,color:#234B82
```

## From C++ to Ruby

Ruby calls `Native::resolve`, which runs everything inside `detail::cpp_protect`. It catches all C++ exceptions, calls the [exception handler](../bindings/exceptions.md#custom-handlers) and then raises a Ruby exception:

![A C++ method throws std::out_of_range. cpp_protect catches it, creates an IndexError and raises it in Ruby.](../assets/architecture/cpp_exception.svg)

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
    classDef ruby fill:#FFF6E0,stroke:#D9A032,color:#74500B
    classDef rice fill:#FDEDEE,stroke:#D9666B,color:#8A2328
    classDef cpp fill:#EAF2FC,stroke:#5B8FD6,color:#234B82
```

Both `Rice::Exception` and `Rice::JumpException` are normal C++ exceptions, so you can catch them. If you do not, then they reach `cpp_protect`, which raises the original Ruby exception or continues the original jump.

## Crossing Several Times

Calls can be nested. For example, Ruby can call a C++ method that yields to a Ruby block. If the block raises an exception then it is converted at each boundary, and the Ruby code that made the first call sees the original exception:

![A Ruby block raises a RuntimeError. protect throws it through C++ as a Rice::Exception, and cpp_protect raises the same RuntimeError in Ruby.](../assets/architecture/ruby_exception.svg)

## See Also

- [Exceptions](../bindings/exceptions.md) - How C++ exceptions map to Ruby exceptions, and how to add your own handler
- [Method Binding](method_binding.md) - Where `cpp_protect` is used when calling methods
