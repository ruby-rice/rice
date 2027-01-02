# Method Binding

Method binding connects C++ functions and methods to Ruby. This is handled by the `Native` class hierarchy.

## Native Hierarchy

The `Native` base class defines the interface for all bound callables:

![NativeFunction, NativeMethod, NativeIterator, NativeAttributeGet, NativeAttributeSet, NativeProc and NativeCallback inherit from Native.](../assets/architecture/native_hierarchy.svg)

| Class                | Used for                                                       |
|----------------------|----------------------------------------------------------------|
| `NativeFunction`     | Functions that do not take `self` (`define_function`)          |
| `NativeMethod`       | Methods, including constructors (`define_method`)              |
| `NativeIterator`     | Iterator methods (`define_iterator`)                           |
| `NativeAttributeGet` | Attribute readers (`define_attr`)                              |
| `NativeAttributeSet` | Attribute writers (`define_attr`)                              |
| `NativeProc`         | C++ function pointers that are returned to Ruby as procs       |
| `NativeCallback`     | Ruby procs that are passed to C++ as function pointers         |

### Native Base Class

```cpp
class Native
{
public:
  // Find the best matching overload and invoke it
  static VALUE resolve(int argc, VALUE* argv, VALUE self);

  // Check if this native matches the given arguments
  virtual Resolved matches(std::map<std::string, VALUE>& values);

  // Invoke the C++ callable
  virtual VALUE operator()(std::map<std::string, VALUE>& values, VALUE self) = 0;

protected:
  std::string name_;
  std::unique_ptr<Return> returnInfo_;
  std::vector<std::unique_ptr<ParameterAbstract>> parameters_;
};
```

Each `Native` subclass:

1. Stores the C++ callable (function pointer, method pointer, or lambda)
2. Stores parameter metadata (names, types, defaults)
3. Implements `matches()` for overload resolution
4. Implements `operator()` to invoke the C++ code

## Method Resolution

When Ruby calls a wrapped method, `Native::resolve()` finds and invokes the correct C++ overload:

```mermaid
flowchart TD
    request["Ruby calls a method"] --> read["Collect the positional arguments, keyword arguments and block"]
    read --> lookup["Look up the Natives for the class and method"]
    lookup --> count{"How many?"}
    count -- one --> invoke["Invoke it"]
    count -- several --> match["Call matches() on each one"]
    match --> sort["Sort by score"]
    sort --> any{"Best score > 0?"}
    any -- yes --> invoke
    any -- no --> error["Raise an ArgumentError that lists the overloads"]

    class request,error ruby
    class read,lookup,match,sort,invoke rice
    classDef ruby fill:#FFF6E0,stroke:#D9A032,color:#74500B
    classDef rice fill:#FDEDEE,stroke:#D9666B,color:#8A2328
    classDef cpp fill:#EAF2FC,stroke:#5B8FD6,color:#234B82
```

If there is only one `Native`, then Rice skips scoring. Instead, converting the arguments raises an exception if they have the wrong type.

There are two special cases where Rice calls the Ruby method of the superclass. One is when `==` has several overloads but none of them match, so that an object can be compared to an object of another type. The other is when `count` is called with a block on a collection, which is implemented by Ruby's `Enumerable` module.

### Overload Resolution Example

Given these overloads:

```cpp
void process(int x);           // Overload 1
void process(double x);        // Overload 2
void process(const string& s); // Overload 3
```

When Ruby calls `process(42)`:

- Overload 1: 0.49 (Ruby Integer -> C++ int)
- Overload 2: 0.42 (Ruby Integer -> C++ double)
- Overload 3: 0.0 (Ruby Integer cannot convert to string)

Overload 1 wins because it has the highest score. See [Overload Resolution](overload_resolution.md) for how scores are calculated.

## Invocation Flow

Once an overload is chosen, its `operator()` does the following:

```mermaid
flowchart TD
    values["Match the Ruby values to parameters and fill in default values"] --> self["Convert self to the C++ object"]
    self --> args["Convert each argument with From_Ruby"]
    args --> gvl{"NoGVL?"}
    gvl -- yes --> release["Release the GVL, call the C++ method, reacquire the GVL"]
    gvl -- no --> invoke["Call the C++ method"]
    release --> result["Convert the result with To_Ruby"]
    invoke --> result
    result --> alive["Apply keepAlive to the arguments and the result"]
    alive --> done["Return to Ruby"]
    release -. throws .-> exception["Apply keepAlive to the arguments, then raise a Ruby exception"]
    invoke -. throws .-> exception

    class values,self,args,result,alive rice
    class release,invoke cpp
    class done,exception ruby
    classDef ruby fill:#FFF6E0,stroke:#D9A032,color:#74500B
    classDef rice fill:#FDEDEE,stroke:#D9666B,color:#8A2328
    classDef cpp fill:#EAF2FC,stroke:#5B8FD6,color:#234B82
```

A C++ method that returns a reference or pointer to its own object, which is common for methods that can be chained, returns the same Ruby object instead of wrapping the C++ object again.

## Parameter Handling

Each parameter is described by a `Parameter` object containing:

- **Type information**: Used for conversion and overload resolution
- **Arg metadata**: Name, default value, whether it's optional

### Default Arguments

Default arguments are stored in `Arg` objects:

```cpp
define_method("greet", &Person::greet,
  Arg("name"),
  Arg("greeting") = "Hello");  // Default value
```

When Ruby omits an argument, Rice uses the stored default.

### Keyword Arguments

Every argument can also be passed by name, using the name given to its `Arg`:

```cpp
define_method("configure", &Config::set,
  Arg("timeout"),
  Arg("retries") = 3);
```

Ruby can then call:

```ruby
obj.configure(30, 5)
obj.configure(timeout: 30, retries: 5)
```

## Registration

When you call `define_method`, Rice verifies the types that the method uses, describes the method with a `NativeMethod` and stores that in the `NativeRegistry`:

![NativeMethod::define verifies the types, defines the Ruby method for the first overload and adds a NativeMethod to the NativeRegistry.](../assets/architecture/define_method.svg)

The `-1` arity tells Ruby to pass all arguments to `resolve()`, which then handles overload resolution. Every overload of a method uses the same Ruby method.

## See Also

- [Types Overview](../types/overview.md) - How arguments are converted
- [Registries](registries.md) - Where natives are stored
- [Methods](../bindings/methods.md) - User guide for defining methods
- [Overloaded Methods](../bindings/overloaded_methods.md) - User guide for overloading
