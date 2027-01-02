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
    set_handler["handlers.set"] --> handlers
    wrap["Creating or freeing a Ruby object"] --> instances

    class modules,types,natives,handlers,instances rice
    class define_module,define_class,define_method,set_handler cpp
    class wrap ruby
    classDef ruby fill:#FFF6E0,stroke:#D9A032,color:#74500B
    classDef rice fill:#FDEDEE,stroke:#D9666B,color:#8A2328
    classDef cpp fill:#EAF2FC,stroke:#5B8FD6,color:#234B82
    class fill,dynamic group
    classDef group fill:#fff,stroke:#8792A0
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
    classDef ruby fill:#FFF6E0,stroke:#D9A032,color:#74500B
    classDef rice fill:#FDEDEE,stroke:#D9666B,color:#8A2328
    classDef cpp fill:#EAF2FC,stroke:#5B8FD6,color:#234B82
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
    classDef ruby fill:#FFF6E0,stroke:#D9A032,color:#74500B
    classDef rice fill:#FDEDEE,stroke:#D9666B,color:#8A2328
    classDef cpp fill:#EAF2FC,stroke:#5B8FD6,color:#234B82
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

Remembers the Ruby modules that are defined with Rice.

Ruby classes that wrap C++ classes are in the `TypeRegistry`, which uses the C++ type as its key. A module does not have a C++ type. It is usually a namespace, or a place to put C++ functions that do not belong to a class. Without the `ModuleRegistry`, Rice would not know which modules an extension defines, and the functions in them could not be found:

```cpp
double area(double radius)
{
  return 3.14159 * radius * radius;
}

extern "C" void Init_my_extension()
{
  // Adds Geometry to the ModuleRegistry, and area to the NativeRegistry
  Module rb_mGeometry = define_module("Geometry").
    define_singleton_function("area", &area, Arg("radius"));

  // Adds Geometry::Shapes to the ModuleRegistry
  Module rb_mShapes = define_module_under(rb_mGeometry, "Shapes");

  // Adds Circle to the TypeRegistry. It is not added to the ModuleRegistry
  define_class_under<Circle>(rb_mShapes, "Circle");
}
```

```cpp
class ModuleRegistry
{
public:
  // Remember a module
  void add(VALUE module);

  // Get a Ruby array of all modules
  VALUE modules();
};
```

**Used when:**

- `define_module` and `define_module_under` add the modules they define
- [rice-doc](../packaging/documentation.md) lists the modules to document. It then uses the `NativeRegistry` to find the functions of each module

Rice does not use the `ModuleRegistry` to call C++ code. It is only for introspection.

**Key design:**

- Stores each module once, even if `define_module` is called several times with the same name
- Includes the modules that Rice defines for itself, such as `Rice` and `Std`
- Does not include modules created by `anonymous_module`, or modules that were not defined with Rice
- The order of the modules is not defined, so sort them if the order matters

## HandlerRegistry

Stores the function that translates C++ exceptions to Ruby exceptions.

When C++ code throws an exception, `detail::cpp_protect` catches it and calls the handler. The handler rethrows the exception to find out what it is. If it recognizes the exception, it throws a `Rice::Exception` with the Ruby exception to raise. Otherwise it lets the exception continue, and Rice uses its [default mapping](../bindings/exceptions.md):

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

extern "C" void Init_my_extension()
{
  detail::Registries::instance.handlers.set(handleException);
}
```

```cpp
class HandlerRegistry
{
public:
  // Replace the handler
  void set(std::function<void()> handler);

  // Get the current handler
  std::function<void()> handler() const;
};
```

**Key design:**

- There is only one handler, so calling `set` replaces the previous one
- The handler applies to all classes and functions of the extension
- The default handler only rethrows the exception, so Rice uses its default mapping

See [Exceptions](exceptions.md) for how exceptions get from C++ to Ruby.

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

![The Ruby garbage collector calls dfree. The Wrapper removes itself from the InstanceRegistry and deletes the C++ object if it owns it.](../assets/architecture/free_object.svg)

## Introspection API

The `ModuleRegistry`, `TypeRegistry` and `NativeRegistry` power Rice's Ruby introspection API. The `InstanceRegistry` and `HandlerRegistry` are only available from C++.

```ruby
# Access via Rice::Registries singleton
registries = Rice::Registries.instance

# List all modules
registries.modules.modules.each { |m| puts m.name }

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
- [ModuleRegistry](../ruby_api/module_registry.md) - Ruby API for ModuleRegistry
- [TypeRegistry](../ruby_api/type_registry.md) - Ruby API for TypeRegistry
- [NativeRegistry](../ruby_api/native_registry.md) - Ruby API for NativeRegistry
