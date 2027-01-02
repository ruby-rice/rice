# Smart Pointer Architecture

This document describes how Rice implements smart pointer support and how to add support for custom smart pointer types.

## Overview

Rice's smart pointer support involves three key components:

1. **Wrapper specialization** - A `Wrapper<SmartPtr<T>>` class that stores the smart pointer and provides access to both the smart pointer and its managed object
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

## Wrapper Specialization

The `Wrapper` class is responsible for storing C++ objects that are wrapped by Ruby. For smart pointers, you need to specialize `Wrapper` to handle the dual nature of smart pointers: they are both a container and provide access to a contained object.

![The wrapper stores the smart pointer, the type of the smart pointer and the type of the object that it manages.](../assets/architecture/smart_pointer.svg)

### Declaration

```cpp
namespace Rice::detail
{
  template<typename T>
  class Wrapper<my_smart_ptr<T>> : public WrapperBase
  {
  public:
    Wrapper(rb_data_type_t* rb_data_type, const my_smart_ptr<T>& data);
    void* get(rb_data_type_t* requestedType) override;

  private:
    my_smart_ptr<T> data_;
    rb_data_type_t* inner_rb_data_type_;
  };
}
```

Key points:

- Inherit from `WrapperBase`
- Store the smart pointer in `data_`
- Store the `rb_data_type_t*` for the inner type `T` in `inner_rb_data_type_`

### Constructor

The constructor must:

1. Call the `WrapperBase` constructor with the `rb_data_type`
2. Store the smart pointer
3. Look up the `rb_data_type_t*` for the inner type

```cpp
template<typename T>
Wrapper<my_smart_ptr<T>>::Wrapper(rb_data_type_t* rb_data_type, const my_smart_ptr<T>& data)
  : WrapperBase(rb_data_type), data_(data)
{
  using Intrinsic_T = intrinsic_type<T>;

  if constexpr (std::is_fundamental_v<Intrinsic_T>)
  {
    inner_rb_data_type_ = Data_Type<Pointer<Intrinsic_T>>::ruby_data_type();
  }
  else
  {
    inner_rb_data_type_ = Data_Type<Intrinsic_T>::ruby_data_type();
  }
}
```

### get() Method

The `get()` method is the heart of smart pointer support. It examines the `requestedType` and returns either the smart pointer or the object that it manages:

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

```cpp
template<typename T>
void* Wrapper<my_smart_ptr<T>>::get(rb_data_type_t* requestedType)
{
  if (rb_typeddata_inherited_p(this->rb_data_type_, requestedType))
  {
    // Caller wants the smart pointer itself
    return &this->data_;
  }
  else if (rb_typeddata_inherited_p(this->inner_rb_data_type_, requestedType))
  {
    // Caller wants the managed object
    return (void*)this->data_.get();
  }
  else
  {
    throw Exception(rb_eTypeError, "wrong argument type (expected %s)",
        requestedType->wrap_struct_name);
  }
}
```

This allows Rice to pass either the smart pointer or the managed object to C++ methods, depending on whether their parameter is a `my_smart_ptr<T>` or a `T&`.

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

1. Specialize `Wrapper<YourSmartPtr<T>>` with a `get()` method that can return either the smart pointer or the managed object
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
  // Wrapper specialization
  template<typename T>
  class Wrapper<my_smart_ptr<T>> : public WrapperBase
  {
  public:
    Wrapper(rb_data_type_t* rb_data_type, const my_smart_ptr<T>& data)
      : WrapperBase(rb_data_type), data_(data)
    {
      using Intrinsic_T = intrinsic_type<T>;

      // Note: The is_fundamental check is only needed if your smart pointer
      // supports fundamental types (int, double, etc.)
      if constexpr (std::is_fundamental_v<Intrinsic_T>)
      {
        inner_rb_data_type_ = Data_Type<Pointer<Intrinsic_T>>::ruby_data_type();
      }
      else
      {
        inner_rb_data_type_ = Data_Type<Intrinsic_T>::ruby_data_type();
      }
    }

    void* get(rb_data_type_t* requestedType) override
    {
      if (rb_typeddata_inherited_p(this->rb_data_type_, requestedType))
      {
        return &this->data_;
      }
      else if (rb_typeddata_inherited_p(this->inner_rb_data_type_, requestedType))
      {
        return (void*)this->data_.get();
      }
      else
      {
        throw Exception(rb_eTypeError, "wrong argument type (expected %s)",
            requestedType->wrap_struct_name);
      }
    }

  private:
    my_smart_ptr<T> data_;
    rb_data_type_t* inner_rb_data_type_;
  };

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
