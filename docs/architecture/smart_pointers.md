# Smart Pointer Architecture

This document describes how Rice implements smart pointer support and how to add support for custom smart pointer types.

## Overview

Rice's smart pointer support involves three key components:

1. **Smart pointer trait** - `is_smart_pointer_v<SmartPtr<T>>` tells Rice that a class is a smart pointer, so that `Wrapper` provides access to both the smart pointer and its managed object
2. **Type verification** - A `Type<SmartPtr<T>>` specialization that registers the smart pointer type with Rice
3. **Ruby class definition** - A function that creates the Ruby class and exposes methods

```mermaid
flowchart LR
    method["define_method uses my_smart_ptr#lt;T#gt;"] --> verify["Type#lt;my_smart_ptr#lt;T#gt;#gt;<br/>::verify"]
    verify --> define["define_my_smart_ptr#lt;T#gt;"]
    define --> klass["Ruby class"]
    request["C++ returns a my_smart_ptr#lt;T#gt;"] --> wrapper["Wrapper#lt;my_smart_ptr#lt;T#gt;#gt;"]
    wrapper --> object["Ruby object"]
    klass -.-> object

    class method,request cpp
    class verify,define,wrapper rice
    class klass,object ruby
    classDef ruby fill:#B3282D,stroke:#7A1B1F,color:#fff
    classDef rice fill:#546E7A,stroke:#37474F,color:#fff
    classDef cpp fill:#00599C,stroke:#003B66,color:#fff
```

## Smart Pointer Trait

The `Wrapper` class is responsible for storing C++ objects that are wrapped by Ruby. Smart pointers have a dual nature: they are an object themselves, and they provide access to the object they manage. To tell Rice that a class is a smart pointer, specialize `is_smart_pointer_v`:

```cpp
namespace Rice::detail
{
  template<typename T>
  constexpr bool is_smart_pointer_v<my_smart_ptr<T>> = true;
}
```

The smart pointer must define:

- `element_type`, the type of the object that it manages
- `get()`, which returns a pointer to the object that it manages

![The wrapper stores the smart pointer, which points to the object that it manages.](../assets/architecture/smart_pointer.svg)

When Rice needs the C++ object from a `Wrapper`, it calls the `get()` method with the type that the C++ method takes. For a smart pointer, `get()` returns either the smart pointer or the object that it manages:

```mermaid
flowchart TD
    get["get(requestedType)"] --> smart{"Is it the type of the smart pointer?"}
    smart -- yes --> ptr["Return a pointer to the smart pointer"]
    smart -- no --> inner{"Is it T, or a base class of T?"}
    inner -- yes --> object["Return a pointer to the managed object"]
    inner -- no --> error["Throw a TypeError"]

    class get,ptr,object,error rice
    classDef ruby fill:#B3282D,stroke:#7A1B1F,color:#fff
    classDef rice fill:#546E7A,stroke:#37474F,color:#fff
    classDef cpp fill:#00599C,stroke:#003B66,color:#fff
```

This allows Rice to pass either the smart pointer or the managed object to C++ methods, depending on whether their parameter is a `my_smart_ptr<T>` or a `T*`, `T&` or `T`. If a method is overloaded for both, then Rice prefers the overload that takes the smart pointer.

The exception is a pointer parameter that is marked with `takeOwnership()`. It does not accept smart pointers, because the object would be freed twice.

## Type Specialization

The `Type` specialization tells Rice how to verify and register the smart pointer type:

```cpp
namespace Rice::detail
{
  template<typename T>
  struct Type<my_smart_ptr<T>>
  {
    static bool verify()
    {
      // First verify the inner type.
      // Note: The is_fundamental check is only needed if your smart pointer
      // supports fundamental types (int, double, etc.)
      bool result = true;
      if constexpr (std::is_fundamental_v<T>)
      {
        result = result && Type<Pointer<T>>::verify();
      }
      else
      {
        result = result && Type<T>::verify();
      }

      // Always define the smart pointer, even if T is not bound, because T could be bound later
      define_my_smart_ptr<T>();

      return result;
    }
  };
}
```

## Ruby Class Definition

Create a function to define the Ruby class with appropriate methods:

```cpp
template<typename T>
Data_Type<my_smart_ptr<T>> define_my_smart_ptr(std::string klassName)
{
  using SmartPtr_T = my_smart_ptr<T>;
  using Data_Type_T = Data_Type<SmartPtr_T>;

  // Generate class name if not provided
  if (klassName.empty())
  {
    detail::TypeDetail<SmartPtr_T> typeDetail;
    klassName = typeDetail.rubyName();
  }

  // Check if already defined (use your own module, not Std)
  Module rb_mModule = define_module("YourModule");
  if (Data_Type_T::check_defined(klassName, rb_mModule))
  {
    return Data_Type_T();
  }

  // Define the Ruby class with methods appropriate for your smart pointer
  Identifier id(klassName);
  Data_Type_T result = define_class_under<detail::intrinsic_type<SmartPtr_T>>(rb_mModule, id).
    define_method("get", &SmartPtr_T::get).
    define_method("empty?", [](SmartPtr_T& self)->bool
    {
      return !self;
    });

  // Forward methods to the managed object
  if constexpr (detail::is_complete_v<T> && !std::is_void_v<T> && !std::is_fundamental_v<T>)
  {
    result.instance_eval(R"(
      define_method(:method_missing) do |method_name, *args, &block|
        self.get.send(method_name, *args, &block)
      end

      define_method(:respond_to_missing?) do |method_name, include_private = false|
        self.get.respond_to?(method_name, include_private)
      end
    )");
  }

  return result;
}
```

## Method and Attribute Forwarding

Ruby code can call the methods and attributes of the managed object directly on the smart pointer. The smart pointer's Ruby class implements `method_missing`, which Ruby calls when an object does not have a method, and forwards the call to the managed object:

```mermaid
sequenceDiagram
    participant Ruby as Ruby code
    participant Ptr as Smart pointer
    participant Obj as Managed object

    Ruby->>Ptr: ptr.empty?
    Ptr-->>Ruby: false
    Ruby->>Ptr: ptr.hello
    Note over Ptr: Does not have a hello method,<br/>so Ruby calls method_missing
    Ptr->>Obj: get.hello
    Obj-->>Ruby: result
```

Methods that the smart pointer defines are not forwarded. For example, if both the smart pointer and the managed object have a `swap` method, then `ptr.swap` calls the smart pointer's version. To call the managed object's version, use `ptr.get.swap`.

## From_Ruby Specialization (Optional)

If your smart pointer has special copy/move semantics (like move-only types), you may need a `From_Ruby` specialization:

```cpp
template <typename T>
class From_Ruby<my_smart_ptr<T>>
{
public:
  From_Ruby() = default;

  explicit From_Ruby(Arg* arg) : arg_(arg)
  {
  }

  double is_convertible(VALUE value)
  {
    switch (rb_type(value))
    {
      case RUBY_T_DATA:
        return Convertible::Exact;
      default:
        return Convertible::None;
    }
  }

  my_smart_ptr<T> convert(VALUE value)
  {
    my_smart_ptr<T>* result = detail::unwrap<my_smart_ptr<T>>(
      value,
      Data_Type<my_smart_ptr<T>>::ruby_data_type(),
      this->arg_ && this->arg_->isOwner());
    return std::move(*result);  // Use std::move for move-only types
  }

private:
  Arg* arg_ = nullptr;
};
```

## Summary

To add support for a custom smart pointer:

1. Specialize `is_smart_pointer_v<YourSmartPtr<T>>`
2. Specialize `Type<YourSmartPtr<T>>` to verify and register the type
3. Create a `define_your_smart_ptr<T>()` function to define the Ruby class
4. Optionally specialize `From_Ruby` if your smart pointer has special copy/move semantics

## Complete Code

Here is all the code together for easy copy-paste:

```cpp
namespace Rice
{
  // Declare this first because the Type specialization uses it
  template<typename T>
  Data_Type<my_smart_ptr<T>> define_my_smart_ptr(std::string klassName = "");
}

namespace Rice::detail
{
  // Smart pointer trait
  template<typename T>
  constexpr bool is_smart_pointer_v<my_smart_ptr<T>> = true;

  // Type specialization
  template<typename T>
  struct Type<my_smart_ptr<T>>
  {
    static bool verify()
    {
      // Note: The is_fundamental check is only needed if your smart pointer
      // supports fundamental types (int, double, etc.)
      bool result = true;
      if constexpr (std::is_fundamental_v<T>)
      {
        result = result && Type<Pointer<T>>::verify();
      }
      else
      {
        result = result && Type<T>::verify();
      }

      // Always define the smart pointer, even if T is not bound, because T could be bound later
      define_my_smart_ptr<T>();

      return result;
    }
  };
}

namespace Rice
{
  // Ruby class definition
  template<typename T>
  Data_Type<my_smart_ptr<T>> define_my_smart_ptr(std::string klassName)
  {
    using SmartPtr_T = my_smart_ptr<T>;
    using Data_Type_T = Data_Type<SmartPtr_T>;

    // Generate class name if not provided
    if (klassName.empty())
    {
      detail::TypeDetail<SmartPtr_T> typeDetail;
      klassName = typeDetail.rubyName();
    }

    // Check if already defined (use your own module, not Std)
    Module rb_mModule = define_module("YourModule");
    if (Data_Type_T::check_defined(klassName, rb_mModule))
    {
      return Data_Type_T();
    }

    // Define the Ruby class with methods appropriate for your smart pointer
    Identifier id(klassName);
    Data_Type_T result = define_class_under<detail::intrinsic_type<SmartPtr_T>>(rb_mModule, id).
      define_method("get", &SmartPtr_T::get).
      define_method("empty?", [](SmartPtr_T& self)->bool
      {
        return !self;
      });

    // Forward methods to the managed object
    if constexpr (detail::is_complete_v<T> && !std::is_void_v<T> && !std::is_fundamental_v<T>)
    {
      result.instance_eval(R"(
        define_method(:method_missing) do |method_name, *args, &block|
          self.get.send(method_name, *args, &block)
        end

        define_method(:respond_to_missing?) do |method_name, include_private = false|
          self.get.respond_to?(method_name, include_private)
        end
      )");
    }

    return result;
  }
}
```

## See Also

- [Incomplete Types](incomplete_types.md) - Handling forward-declared types, including smart pointers to incomplete types
