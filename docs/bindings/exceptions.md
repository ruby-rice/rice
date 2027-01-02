# Exceptions

Rice automatically handles exceptions - making sure that C++ exceptions do not propagate to Ruby code and Ruby exceptions do not propagate to C++. If either happen then your program will crash.

It may be necessary, however, for your C++ code to call Ruby code. And that Ruby code, in turn, may call into C++ code. Rice makes it easy to handle that situation as explained below.

## Exceptions Translation

When Ruby code calls C++ functions or methods or reads or writes C++ attributes, Rice installs an exception handler that traps any raised C++ exceptions. The handler then translates the C++ exception to a Ruby exception and re-raises it so that it can be handled by the calling Ruby code.

The mapping of C++ exceptions to Ruby exceptions is summarized in the table below:

| C++ Exception                             | Ruby Exception     |
|-------------------------------------------|-------------------|
| `std::bad_alloc`                          | `NoMemoryError`   |
| `std::domain_error`                       | `FloatDomainError`|
| `std::exception`                          | `RuntimeError`    |
| `std::invalid_argument`                   | `ArgumentError`   |
| `std::filesystem::filesystem_error`       | `IOError`         |
| `std::length_error`                       | `IndexError`      |
| `std::out_of_range`                       | `IndexError`      |
| `std::overflow_error`                     | `RangeError`      |
| `std::range_error`                        | `RangeError`      |
| `std::regex_error`                        | `RegexpError`     |
| `std::system_error`                       | `SystemCallError` |
| `std::underflow_error`                    | `RangeError`      |
| `Rice::Exception`                         | The Ruby exception it contains |
| Any other exception                       | `RuntimeError`    |

`Rice::Exception` is a C++ exception that contains a Ruby exception. Throw it to raise a specific Ruby exception.

## Custom Handlers

You can also install your own exception handler, for example to translate the exceptions of a C++ library to Ruby exceptions. A handler is a function, lambda or functor that takes no arguments. It is called while the C++ exception is being handled, so it uses `throw;` to rethrow the exception and then catches the types it knows about:

```cpp
void handleException()
{
  try
  {
    throw;
  }
  catch (const MyException& exception)
  {
    throw Rice::Exception(rb_eIOError, "%s", exception.what());
  }
}

extern "C"
void Init_test()
{
  detail::Registries::instance.handlers.set(handleException);

  Data_Type<Test> rb_cTest =
    define_class<Test>("Test")
    .define_constructor(Constructor<Test>())
    .define_method("hello", &Test::hello)
    .define_method("error", &Test::error);
}
```

Now when `Test::error` throws a `MyException`, Ruby raises an `IOError`. Exceptions that the handler does not catch are converted using the table above.

There is one handler, so setting a new handler replaces the previous one. It is used when Ruby calls C++ functions or reads and writes attributes. It is also used by `cpp_protect` (see [C++ Exceptions](#c-exceptions)).

## Ruby Exceptions

If your C++ code calls a Ruby API it must protect the call to catch any Ruby exceptions. Rice provides a `protect` method do this. For example, assume you have implemented an `each` method to add enumerable support to a custom C++ class. The `each` method should yield values to a user specified block using `rb_yield`. However if you directly call `rb_yield` and the Ruby code raises an exception, your program will crash. Instead, use the `protect` function:

```cpp
      .define_method("each", [](T& vector) -> Object
      {
        for (Value_T& item : vector)
        {
          VALUE element = detail::To_Ruby<Value_T>().convert(item);
          detail::protect(rb_yield, element);
        }

        return vector;
```

In almost all cases, the `protect` method will correctly map its function parameters to the Ruby API being called. However, in rare instances you must help it deduce the correct parameter types. See the C++ Exceptions section below for an example.

Rice uses a similar class called `JumpException` to handle symbols thrown by
Ruby's `throw`/`catch` or other non-local jumps from inside the Ruby VM.

## C++ Exceptions

If your C++ code calls a Ruby API which then in turns calls C++ code, you will need to catch any potential C++ exceptions. This is an uncommon case, but can happen when iterating over a Ruby collection from C++. For example:

```cpp
  static int convertPair(VALUE key, VALUE value, VALUE user_data)
  {
    // Get the map
    std::map<T, U>* result = (std::map<T, U>*)(user_data);

    // This method is being called from Ruby so we cannot let any C++
    // exceptions propagate back to Ruby
    return cpp_protect([&]
    {
      result->operator[](From_Ruby<T>().convert(key)) = From_Ruby<U>().convert(value);
      return ST_CONTINUE;
    });
  }

  static std::map<T, U> createFromHash(VALUE value)
  {
    std::map<T, U> result;
    VALUE user_data = (VALUE)(&result);

    // MSVC needs help here, but g++ does not
    using Rb_Hash_ForEach_T = void(*)(VALUE, int(*)(VALUE, VALUE, VALUE), VALUE);
    detail::protect<Rb_Hash_ForEach_T>(rb_hash_foreach, value, convertPair, user_data);

    return result;
  }
```

This code creates a new [std::map](../stl/map.md) from a Ruby hash. To do this, it iterates over the hash  using `rb_hash_foreach`. The `rb_hash_foreach` function takes a pointer to a C++ function, in our case called `convertPair`. Note this is a rare case where the `protect` call needs help understanding the types of the method it is calling. In this case, the function signature of `rb_hash_foreach` is `void(*)(VALUE, int(*)(VALUE, VALUE, VALUE), VALUE)`.

For each item in the hash, Ruby calls the `convertPair` function. Thus we have gone from C++ to Ruby to C++. The `convertPair` function must catch any raised C++ exceptions. It does that by wrapping the function's code inside a `cpp_protect` lambda:

```cpp
    // This method is being called from Ruby so we cannot let any C++
    // exceptions propagate back to Ruby
    return cpp_protect([&]
    {
      result->operator[](From_Ruby<T>().convert(key)) = From_Ruby<U>().convert(value);
      return ST_CONTINUE;
    });
```
