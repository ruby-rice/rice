# Enumerators

Although not used that frequently, Ruby supports enumerators that enable both internal and external iteration. The easiest way to create an enumerator is to not pass a block to an enumerable method. For example:

```ruby
a = [1, 2, 3, 4, 5]

# Common way to iterate
a.each do |i|
  puts i
end

# Get an enumerator instead
enumerator = a.each

# Now use it
enumerator.map do |i|
  i * 2
end
```

Rice has built-in support to returning enumerators for STL containers such as [std::vector](../stl/vector.md), [std::map](../stl/map.md) and [std::unordered_map](../stl/unordered_map.md).

You can add the same support to your own classes with `define_iterator`:

```cpp
define_class<Container>("Container")
  .define_iterator(&Container::begin, &Container::end);
```

See [Iterators](../bindings/iterators.md) for how to use it. The rest of this page explains how it works.

## Implementation

`define_iterator` creates a `NativeIterator`, which stores pointers to the `begin` and `end` methods. Each time Ruby calls `each`, it checks if there is a block:

```mermaid
flowchart TD
    each["container.each"] --> block{"Is there a block?"}
    block -- no --> enumerator["Create an Enumerator and return it"]
    block -- yes --> begin["Call begin() and end()"]
    begin --> done{"it == end?"}
    done -- no --> convert["Convert *it with To_Ruby"]
    convert --> keep["Keep the container alive as long as the element"]
    keep --> yield["Yield the element to the block"]
    yield -- "++it" --> done
    done -- yes --> self["Return self"]

    class each,yield,enumerator,self ruby
    class convert,keep rice
    class begin cpp
    classDef ruby fill:#B3282D,stroke:#7A1B1F,color:#fff
    classDef rice fill:#546E7A,stroke:#37474F,color:#fff
    classDef cpp fill:#00599C,stroke:#003B66,color:#fff
```

## Creating an Enumerator

If there is no block, then Rice creates an enumerator by calling Ruby's `rb_enumeratorize_with_size`. The enumerator remembers the container and the name of the method. It does not iterate until Ruby asks it to, and then it calls the same method again, but this time with a block:

```mermaid
sequenceDiagram
    participant Ruby as Ruby code
    participant Enum as Enumerator
    participant Iter as NativeIterator
    participant Cpp as C++ container

    Ruby->>Iter: container.each
    Iter-->>Ruby: enumerator
    Ruby->>Enum: enumerator.map { ... }
    Enum->>Iter: container.each { ... }
    Iter->>Cpp: begin(), end()
    loop each element
        Iter->>Enum: yield element
        Enum->>Ruby: yield element
    end
    Ruby->>Enum: enumerator.size
    Enum->>Iter: size function
    Iter->>Cpp: std::distance(begin(), end())
    Iter-->>Ruby: number of elements
```

The size function is a plain C function pointer, so it cannot capture the `NativeIterator` that created the enumerator. Instead, Rice stores the Ruby class and method ID in hidden attributes on the enumerator, and the size function uses them to find the `NativeIterator` in the [NativeRegistry](registries.md#nativeregistry). The names of the attributes do not start with `@`, so Ruby code cannot see them.

## Yielding to a Block

Rice converts each element using the iterator's `reference` type. If the iterator returns a reference, then the element is not copied. Instead, the Ruby object refers to the element inside the container, and keeps the container alive so that the element is not freed while Ruby is using it.

The block may raise an exception or use `break`, so the element is yielded using [detail::protect](exceptions.md#from-ruby-to-c).

## Returning Self

After the last element, `each` returns `self`, just like `Array#each`. That enables method chaining.

## See Also

- [Iterators](../bindings/iterators.md) - How to define iterators
- [Method Binding](method_binding.md) - How Ruby calls a `NativeIterator`
