# Type Binding

Type binding connects C++ types to Ruby classes. This is handled by two key classes: `Data_Type<T>` for registration and `Wrapper<T>` for object storage.

## Data_Type<T>

`Data_Type<T>` is the central class that binds a C++ type to a Ruby class. When you write:

```cpp
define_class<MyClass>("MyClass")
```

Rice creates a Ruby class and registers the binding in the `TypeRegistry`. This mapping persists for the lifetime of the Ruby process.

**Key responsibilities:**

- Creates Ruby class with `rb_define_class`
- Sets up `rb_data_type_t` for Ruby's garbage collector
- Provides fluent interface for defining methods, constructors, attributes
- Tracks inheritance relationships between C++ types

### Class Hierarchy

`Data_Type<T>` inherits from `Class`, which inherits from `Module`:

```mermaid
classDiagram
    direction LR
    Object <|-- Module
    Module <|-- Class
    Class <|-- Data_Type~T~
    Data_Type~T~ <|-- Enum~T~
```

This means `Data_Type<T>` has access to all module/class methods like `define_method`, `define_singleton_method`, `include_module`, etc.

### One-Time Binding

Each C++ type is bound to one Ruby class. If you define the same type again, Rice returns the class that already exists. If the second name is different, then it becomes another name for the same class:

```cpp
define_class<Foo>("Foo");   // Creates the Ruby class Foo
define_class<Foo>("Bar");   // Does not create a class. Bar is now the same class as Foo
```

Rice stores the Ruby class and its `rb_data_type_t` in static members of `Data_Type<T>`.

## Creating Objects

Ruby creates an object in two steps, and the C++ object only exists after the second one. `define_constructor` sets up both:

```mermaid
sequenceDiagram
    participant Ruby as Ruby code
    participant Alloc as default_allocation_func
    participant Con as Constructor#lt;MyClass#gt;
    participant Reg as InstanceRegistry

    Ruby->>Alloc: MyClass.new(42)
    Note over Alloc: TypedData_Wrap_Struct<br/>without a C++ object
    Alloc-->>Ruby: empty Ruby object
    Ruby->>Con: initialize(42)
    Note over Con: new MyClass(42)
    Note over Con: Store it in a Wrapper#lt;MyClass*#gt;<br/>that is owned by Ruby
    Con->>Reg: add
    Con-->>Ruby: done
```

If a Ruby subclass overrides `initialize` and does not call `super`, then the second step never happens. Rice detects that and raises an exception the first time the object is used.

## Wrapper<T>

When a C++ object is returned to Ruby, it must be stored in a way Ruby's garbage collector can manage. `Wrapper<T>` handles this.

![A Ruby object refers to its class, its rb_data_type_t and its Wrapper. The Wrapper refers to the C++ object and to other Ruby objects that it keeps alive.](../assets/architecture/wrapped_object.svg)

### Template Specializations

Different specializations handle different storage needs:

![Wrapper of T contains the C++ object. Wrapper of T pointer points to an object that Ruby deletes if it is the owner. Wrapper of T reference refers to an object that Ruby never deletes.](../assets/architecture/wrapper_storage.svg)

**Value types** (`Wrapper<T>`)

```cpp
template <typename T>
class Wrapper : public WrapperBase
{
  T data_;  // Stores object directly (copy or move)
};
```

**Pointer types** (`Wrapper<T*>`)

```cpp
template <typename T>
class Wrapper<T*> : public WrapperBase
{
  T* data_;  // Stores pointer, WrapperBase::isOwner_ tracks ownership
};
```

**Reference types** (`Wrapper<T&>`)

```cpp
template <typename T>
class Wrapper<T&> : public WrapperBase
{
  T& data_;  // Stores reference (never owns)
};
```

There is also a specialization for `T**`. All of them support [smart pointers](smart_pointers.md).

### Choosing a Wrapper

`detail::wrap` picks the specialization based on what the C++ method returns and who owns it:

```mermaid
flowchart TD
    start["C++ returns an object"] --> kind{"How?"}
    kind -- "T*" --> lookupP{"Already in the InstanceRegistry?"}
    kind -- "T&" --> owner{"Return().takeOwnership()?"}
    kind -- "T" --> copy
    owner -- yes --> copy{"Can T be copied?"}
    owner -- no --> lookupR{"Already in the InstanceRegistry?"}
    lookupP -- yes --> existing["Return the existing Ruby object"]
    lookupR -- yes --> existing
    lookupP -- no --> pointer["Wrapper#lt;T*#gt;"]
    lookupR -- no --> reference["Wrapper#lt;T&#gt;"]
    copy -- yes --> value["Wrapper#lt;T#gt;<br/>holds a copy"]
    copy -- "no, move it" --> moved["Wrapper#lt;T#gt;<br/>holds the moved object"]

    class start cpp
    class existing ruby
    class pointer,reference,value,moved rice
    classDef ruby fill:#B3282D,stroke:#7A1B1F,color:#fff
    classDef rice fill:#546E7A,stroke:#37474F,color:#fff
    classDef cpp fill:#00599C,stroke:#003B66,color:#fff
```

By default, the [InstanceRegistry](registries.md#instanceregistry) only tracks C++ objects that Ruby owns, so a pointer or reference to an object that C++ owns gets a new Ruby object each time.

An [incomplete type](incomplete_types.md) can be neither copied nor moved, so a reference to one always uses `Wrapper<T&>`.

### Ownership

The `isOwner_` flag determines whether the wrapper deletes the C++ object when Ruby garbage collects it:

- **Owner**: Wrapper deletes the object in its destructor
- **Non-owner**: Wrapper leaves the object alone

Ownership rules:

- Objects created via Ruby constructors are owned
- Objects returned by value are owned (copied or moved into the wrapper)
- Objects returned by pointer: controlled by `Return().takeOwnership()`
- Objects returned by reference are not owned, unless `Return().takeOwnership()` tells Rice to make a copy

## Ruby Integration

### rb_data_type_t

Rice uses Ruby's typed data API (`rb_data_type_t`) to integrate with the garbage collector:

```cpp
rb_data_type_t rb_data_type = {
  .wrap_struct_name = "MyClass",
  .function = {
    .dmark = mark_callback,   // Mark referenced Ruby objects
    .dfree = free_callback,   // Delete C++ object
    .dsize = size_callback    // Report memory usage
  }
};
```

**mark callback**: Called during GC marking phase. Rice marks any Ruby objects stored in `keepAlive_` to prevent premature collection.

**free callback**: Called when Ruby collects the object. Deletes the C++ object if the wrapper is the owner.

**size callback**: Reports memory usage for Ruby's memory profiling.

The diagram below shows the life of a Ruby object that owns its C++ object:

```mermaid
stateDiagram-v2
    direction LR
    [*] --> Empty: allocate
    Empty --> Live: initialize creates<br/>the C++ object
    Live --> Live: GC mark calls dmark<br/>on reachable objects
    Live --> Freed: unreachable, GC calls dfree
    Freed --> [*]: Wrapper deletes<br/>the C++ object
```

### Keep Alive

Sometimes a C++ object refers to another C++ object that belongs to a Ruby object. Ruby does not know that, so it could free the second object too early. The `keepAlive_` list tells it:

![The Ruby container's wrapper lists the Ruby listener in keepAlive_, so the listener's C++ object is not freed while the C++ container still points to it.](../assets/architecture/keep_alive.svg)

```cpp
class WrapperBase
{
  std::vector<VALUE> keepAlive_;  // Ruby objects to mark

  void addKeepAlive(VALUE value);
  void ruby_mark();  // Marks all keepAlive_ values
};
```

The list is filled in two cases:

- `Arg("listener").keepAlive()` adds the argument to the list of `self`, so the argument lives at least as long as `self`. This is the case shown above.
- `Return().keepAlive()` adds `self` to the list of the returned object, so `self` lives at least as long as the returned object.

## See Also

- [Types Overview](../types/overview.md) - How types are converted
- [Memory Management](../bindings/memory_management.md) - Ownership when returning objects
