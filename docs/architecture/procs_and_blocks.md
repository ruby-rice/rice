# Procs and Blocks

Rice provides bidirectional support for Ruby procs/blocks and C++ function pointers. This enables two key use cases:

1. **C++ to Ruby**: Wrapping C++ function pointers as Ruby procs
2. **Ruby to C++**: Passing Ruby blocks/procs to C++ code

```mermaid
flowchart LR
    subgraph toRuby["C++ to Ruby"]
        direction LR
        fp["Function pointer"] --> np["NativeProc"] --> proc1["Ruby proc"]
    end
    subgraph toCpp["Ruby to C++"]
        direction LR
        proc2["Ruby proc or block"]
        proc2 -- "Arg.setValue()" --> value["VALUE"]
        proc2 --> lambda["Lambda that<br/>holds a Pin"] --> function["std::function"]
        proc2 --> nc["NativeCallback"] --> callback["Function pointer"]
    end
    toRuby ~~~ toCpp

    class proc1,proc2 ruby
    class np,lambda,nc rice
    class fp,value,function,callback cpp
    classDef ruby fill:#B3282D,stroke:#7A1B1F,color:#fff
    classDef rice fill:#546E7A,stroke:#37474F,color:#fff
    classDef cpp fill:#00599C,stroke:#003B66,color:#fff
```

## C++ Function Pointers to Ruby Procs

When a C++ function returns a function pointer, Rice automatically wraps it as a Ruby `Proc`.

### Example

```cpp
int square(int i)
{
  return i * i;
}

auto getSquareFunction()
{
  return square;  // Returns function pointer
}

// Expose to Ruby
define_module_function("square_proc", getSquareFunction);
```

Ruby code can then call:

```ruby
proc = square_proc
proc.call(9)  # => 81
```

### How It Works

The `To_Ruby` specialization for function pointers uses `NativeProc` to create the wrapper:

```cpp
template<typename Return_T, typename ...Parameter_Ts>
class To_Ruby<Return_T(*)(Parameter_Ts...)>
{
  VALUE convert(Proc_T proc)
  {
    return NativeProc<Proc_T>::createRubyProc(proc);
  }
};
```

`NativeProc::createRubyProc`:

1. Creates a `NativeProc` instance storing the C++ function pointer
2. Wraps it in a Ruby proc via `rb_proc_new`
3. Attaches a finalizer to clean up the `NativeProc` when the Ruby proc is garbage collected

When Ruby invokes the proc, `NativeProc::resolve` is called:

```mermaid
sequenceDiagram
    participant Ruby as Ruby code
    participant Proc as Ruby proc
    participant Native as NativeProc
    participant Cpp as square

    Ruby->>Proc: call(9)
    Proc->>Native: resolve
    Note over Native: From_Ruby#lt;int#gt;
    Native->>Cpp: square(9)
    Cpp-->>Native: 81
    Note over Native: To_Ruby#lt;int#gt;
    Native-->>Ruby: 81
```

## Ruby Blocks and Procs to C++

Rice *always* converts Ruby blocks to procs. When Ruby passes a block to a method, Rice captures it via `rb_block_proc` and passes it as the last argument:

```cpp
// In Native.ipp
if (protect(rb_block_given_p))
{
  std::string key = "arg_" + std::to_string(result.size());
  result[key] = protect(rb_block_proc);
}
```

To receive a block in your C++ method, you must:

1. Include a `VALUE` parameter at the end of your function signature
2. Mark that parameter with `Arg("name").setValue()`

If you omit `setValue()`, Rice will attempt to convert the proc using `From_Ruby`, resulting in an error like "Proc cannot be converted to Integer".

### Invoking Procs in C++

Use Rice's `Object` class to invoke the proc. This works uniformly whether Ruby passed a block or an explicit proc:

```cpp
int squareWithProc(int i, VALUE proc)
{
  Object result = Object(proc).call("call", i);
  return From_Ruby<int>().convert(result);
}

define_module_function("square_with_proc", squareWithProc,
  Arg("i"), Arg("proc").setValue());
```

This can be called from Ruby with a block:

```ruby
square_with_proc(7) { |i| i * i }  # => 49
```

Or with an explicit proc:

```ruby
proc = Proc.new { |i| i * i }
square_with_proc(4, proc)  # => 16
```

## Ruby Procs to std::function

Rice also supports converting a Ruby proc or lambda directly to a `std::function`
parameter.

```cpp
int invokeFunction(std::function<int(int, int)> func, int a, int b)
{
  return func(a, b);
}

define_module_function("invoke_function", &invokeFunction);
```

Ruby code can pass either an explicit `Std::Function...` wrapper or a raw proc:

```ruby
proc = Proc.new { |a, b| a * b }
invoke_function(proc, 5, 3)  # => 15
```

### How It Works

Rice synthesizes a C++ lambda that:

1. Captures the Ruby proc in a `Pin`
2. Invokes the proc via `Object(proc.value()).call("call", ...)`
3. Converts the Ruby return value back to the requested C++ type

The captured `Pin` keeps the Ruby proc alive for as long as the synthesized
`std::function` exists.

```mermaid
sequenceDiagram
    participant Ruby as Ruby proc
    participant Lambda as std::function
    participant Cpp as invokeFunction

    Cpp->>Lambda: func(5, 3)
    Note over Lambda: To_Ruby#lt;int#gt; for each argument
    Lambda->>Ruby: call(5, 3)
    Ruby-->>Lambda: 15
    Note over Lambda: From_Ruby#lt;int#gt;
    Lambda-->>Cpp: 15
```

## Callbacks

A C++ function can also take a plain function pointer, which cannot store which Ruby proc to call. Rice creates a `NativeCallback` that stores the proc, and gives C++ a function pointer that leads to it:

```mermaid
flowchart TD
    proc["Ruby proc"] --> ffi{"Is Rice built with libffi?"}
    ffi -- yes --> closure["Create a new C function for each proc"]
    ffi -- no --> static["Use one C function for each callback type"]
    closure --> many["Many procs of the same type can be used at once"]
    static --> one["Only the last proc of each type is called"]

    class proc ruby
    class closure,static rice
    classDef ruby fill:#B3282D,stroke:#7A1B1F,color:#fff
    classDef rice fill:#546E7A,stroke:#37474F,color:#fff
    classDef cpp fill:#00599C,stroke:#003B66,color:#fff
```

Rice does not know when C++ stops using the function pointer, so a `NativeCallback` and its proc are never freed.

For more complex callback scenarios where C++ code stores and later invokes Ruby procs (such as event handlers or async callbacks), see the [Callbacks](../bindings/callbacks.md) documentation. This covers:

- C-style callback registration
- LibFFI closures for multiple callbacks of the same type
- Passing user data through callbacks

## See Also

- [Callbacks](../bindings/callbacks.md) - C-style callback support
- [Method Binding](method_binding.md) - Native hierarchy including NativeProc and NativeCallback
