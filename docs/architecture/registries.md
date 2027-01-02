# Registries

Rice maintains several registries to track bindings at runtime. These enable type lookup, method resolution, and introspection.

```mermaid
flowchart LR
    subgraph fill["Filled when the extension loads"]
        direction TB
        modules["ModuleRegistry<br/>Ruby modules"]
        types["TypeRegistry<br/>C++ type to Ruby class"]
        natives["NativeRegistry<br/>Ruby method to C++ code"]
        handlers["HandlerRegistry<br/>C++ exception handler"]
    end
    subgraph dynamic["Changes while Ruby runs"]
        instances["InstanceRegistry<br/>C++ object to Ruby object"]
    end

    define_module --> modules
    define_class --> types
    define_method --> natives
    register_handler --> handlers
    wrap["Creating or freeing a Ruby object"] --> instances

    class modules,types,natives,handlers,instances rice
    class define_module,define_class,define_method,register_handler cpp
    class wrap ruby
    classDef ruby fill:#B3282D,stroke:#7A1B1F,color:#fff
    classDef rice fill:#546E7A,stroke:#37474F,color:#fff
    classDef cpp fill:#00599C,stroke:#003B66,color:#fff
```

## Registries Singleton

All registries are members of a single global object, `Registries::instance`:

```cpp
class Registries
{
public:
  static Registries instance;

  HandlerRegistry handlers;
  InstanceRegistry instances;
  ModuleRegistry modules;
  NativeRegistry natives;
  TypeRegistry types;
};
```

## TypeRegistry

Maps C++ types to Ruby classes. The TypeRegistry serves two important purposes:

### 1. Polymorphism Support

When a C++ method returns a base class pointer that actually points to a derived class, Rice uses RTTI (`typeid`) to look up the derived type in the registry and wrap it as the correct Ruby class. For example:

```cpp
class Base
{
  virtual ~Base() = default;
};

class Derived : public Base
{
};

Base* create()
{
  return new Derived();
}  // Returns Derived* as Base*
```

When `create()` is called from Ruby, Rice uses `typeid(*result)` to discover the object is actually a `Derived`, looks it up in the TypeRegistry, and wraps it as the Ruby class for `Derived` instead of the one for `Base`:

```mermaid
flowchart TD
    create["create() returns Base*"] --> typeid["typeid(*result) is Derived"]
    typeid --> derived{"Is Derived registered?"}
    derived -- yes --> wrapDerived["Wrap it as Derived"]
    derived -- no --> base{"Is Base registered?"}
    base -- yes --> wrapBase["Wrap it as Base"]
    base -- no --> error["Raise an ArgumentError:<br/>Type is not registered with Rice"]

    class create cpp
    class typeid,wrapDerived,wrapBase rice
    class error ruby
    classDef ruby fill:#B3282D,stroke:#7A1B1F,color:#fff
    classDef rice fill:#546E7A,stroke:#37474F,color:#fff
    classDef cpp fill:#00599C,stroke:#003B66,color:#fff
```

Falling back to `Base` is needed to support [directors](../bindings/directors.md), and C++ classes that are private to a library.

> **Note:** This requires [RTTI](../packaging/build_settings.md#rtti) to be enabled.

### 2. Unregistered Type Detection

As Rice processes `define_class`, `define_constructor`, `define_method`, `define_attr`, etc., it tracks every C++ type it encounters. Types that are used but not yet registered are added to an "unverified" list. At the end of your extension's `Init_` function, you can call `validateTypes` to find the types that were used but never registered with `define_class<T>()`. It raises an exception that lists them:

```cpp
detail::Registries::instance.types.validateTypes();
```

This helps developers catch errors early. Without this, an unregistered type would only fail at runtime when Ruby code actually calls a method that uses that type.

```cpp
class TypeRegistry
{
public:
  // Register a C++ type
  template <typename T>
  void add(VALUE klass, rb_data_type_t* rbType);

  // Check if a type is registered
  template <typename T>
  bool isDefined();

  // Check if a type is registered and if not remember that it is unverified
  template <typename T>
  bool verify();

  // Get the Ruby class for an object, which may be a child class of T
  template <typename T>
  std::pair<VALUE, rb_data_type_t*> figureType(const T& object);

  // Raise an exception if there are any unverified types
  void validateTypes();
};
```

**Used when:**

- `To_Ruby<T>` needs to find the Ruby class to wrap an object
- Polymorphic returns need to find the derived class
- Introspection APIs list all wrapped classes
- `define_method`, `define_attr`, etc. check that the types they use are registered

**Key design:**

- Uses `std::type_index` as the key (from `typeid(T)`, or `typeid(T*)` for [incomplete types](incomplete_types.md))
- Stores both the Ruby class VALUE and the `rb_data_type_t` pointer
- Tracks unverified types for developer feedback

## NativeRegistry

Stores all wrapped C++ functions, methods, and attributes.

![The key is a Ruby class and method ID. The value is a list of Native objects, one per C++ overload.](../assets/architecture/native_registry.svg)

```cpp
class NativeRegistry
{
public:
  // Add an overload for a method
  void add(VALUE klass, ID methodId, std::unique_ptr<Native>& native);

  // Replace all overloads of a method
  void replace(VALUE klass, ID methodId, std::unique_ptr<Native>& native);

  // Get all overloads for a method
  std::vector<std::unique_ptr<Native>>& lookup(VALUE klass, ID methodId);

  // Get all natives for a class (for introspection)
  std::vector<Native*> lookup(VALUE klass);
  std::vector<Native*> lookup(VALUE klass, NativeKind kind);
};
```

**Used when:**

- `Native::resolve()` finds overload candidates
- Introspection APIs enumerate methods for a class

**Key design:**

- Indexed by (klass, method ID) for fast lookup during calls
- Owns the `Native` objects, which are never copied

## InstanceRegistry

Tracks which Ruby objects wrap which C++ instances, so that returning the same C++ object twice returns the same Ruby object:

```mermaid
flowchart TD
    ret["C++ returns a pointer or reference"] --> track{"Does the mode track this object?"}
    track -- no --> create["Create a Ruby object and a Wrapper"]
    track -- yes --> lookup{"Is its address and type in the registry?"}
    lookup -- yes --> existing["Return the existing Ruby object"]
    lookup -- no --> add["Create a Ruby object and a Wrapper and add them to the registry"]

    class ret cpp
    class existing ruby
    class create,add rice
    classDef ruby fill:#B3282D,stroke:#7A1B1F,color:#fff
    classDef rice fill:#546E7A,stroke:#37474F,color:#fff
    classDef cpp fill:#00599C,stroke:#003B66,color:#fff
```

By default, Rice only tracks C++ objects that Ruby owns. See [Instance Registry](../bindings/instance_registry.md) for the available modes and when to use them.

```cpp
class InstanceRegistry
{
public:
  // Find the Ruby object for a C++ object, returns Qnil if there isn't one
  template <typename T>
  VALUE lookup(T* cppInstance, rb_data_type_t* rb_data_type, bool isOwner);

  // Register the Ruby object that wraps a C++ object
  template <typename T>
  void add(T* cppInstance, rb_data_type_t* rb_data_type, VALUE rubyInstance, bool isOwner);

  // Remove a wrapper, called when it is destroyed
  void remove(WrapperBase* wrapper);
};
```

**Key design:**

- Uses the address and the type of the C++ object as the key. The address is not enough because an object and its first member have the same address
- Does not prevent Ruby objects from being garbage collected
- When Ruby frees an object, the destructor of its `Wrapper` removes the entry

## ModuleRegistry

Tracks defined modules for introspection.

```cpp
class ModuleRegistry
{
public:
  void add(VALUE module);
  VALUE modules();
};
```

**Used when:**

- Introspection APIs list all defined modules

## Lifecycle

### Initialization

Except for the `InstanceRegistry`, registries are populated during extension initialization:

```cpp
extern "C" void Init_my_extension()
{
  // Each define_class/define_method populates registries
  define_class<Foo>("Foo")
    .define_method("bar", &Foo::bar);
}
```

After `Init_my_extension` returns, they should be treated as read-only.

### Thread Safety

The registries do not use locks. They are protected by Ruby's GVL, so only one thread uses them at a time. That includes methods that are defined with `NoGVL`, because the GVL is only released while the C++ method runs.

The registries are not safe to use with Ractors, which do not share a GVL.

### Garbage Collection

The `InstanceRegistry` does not stop Ruby from garbage collecting objects. Instead, it is told when that happens:

```mermaid
sequenceDiagram
    participant GC as Ruby GC
    participant Wrapper as Wrapper#lt;T*#gt;
    participant Registry as InstanceRegistry
    participant Cpp as C++ object

    GC->>Wrapper: dfree
    Wrapper->>Registry: remove(this)
    opt isOwner_
        Wrapper->>Cpp: delete
    end
```

## Introspection API

The registries power Rice's Ruby introspection API:

```ruby
# Access via Rice::Registries singleton
registries = Rice::Registries.instance

# List all wrapped classes
registries.types.klasses.each { |k| puts k.name }

# Get methods for a class
registries.natives.native_methods(MyClass).each do |native|
  puts native.name
end
```

See [Ruby API](../ruby_api/overview.md) for the full Ruby API documentation.

## See Also

- [Registries](../ruby_api/registries.md) - Ruby API for Registries
- [TypeRegistry](../ruby_api/type_registry.md) - Ruby API for TypeRegistry
- [NativeRegistry](../ruby_api/native_registry.md) - Ruby API for NativeRegistry
