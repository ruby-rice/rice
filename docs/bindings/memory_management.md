# Memory Management

The trickiest part of wrapping a C++ API is correctly managing memory shared between C++ and Ruby. It is critical to get this right - otherwise your program *will* crash. The key to getting it right is being crystal clear on who owns each piece of memory.

Rice divides native types into Builtin types and external types. Builtin types are copied between C++ and Ruby while external types are wrapped. For additional information about builtin types please refer to the [Type Conversions](../types/conversion.md) section.

The rest of this section discusses how to manage memory of external types.

## C++ to Ruby

By default Rice assumes that C++ instances passed to Ruby continue to be owned by C++. Thus there is no transfer of ownership. In this case, the transfer follows these rules:

| Method Return Type (T) | C++ to Ruby      | Cleanup                                      |
|------------------------|------------------|----------------------------------------------|
| Value (T)              | Copy constructor | Ruby frees the copy, C++ the original        |
| Reference (T&)         | No copy          | C++ frees the C++ instance                   |
| Pointer (T*)           | No copy          | C++ frees the C++ instance                   |

However, many APIs transfer ownership of returned values to the caller. Thus Ruby take ownership of the value. In this case the transfer follows these rules:

| Method Return Type (T) | C++ to Ruby      | Cleanup                                      |
|------------------------|------------------|----------------------------------------------|
| Value (T)              | Copy constructor | Ruby frees the copy, C++ the original        |
| Reference (T&)         | Move constructor | Ruby frees the C++ instance                  |
| Pointer (T*)           | No copy          | Ruby frees the C++ instance                  |

Let's look at an example:

```cpp
class MyClass
{
}

class Factory
{
public:
  static MyClass* create()
  {
    return new MyClass();;
  }
}

extern "C"
void Init_test()
{
  Data_Type<MyClass> rb_cMyClass = define_class<MyClass>("MyClass");

  Data_Type<Factory> rb_cFactory = define_class<Factory>("Factory")
      .define_function("create", &Factory::create); <--- WRONG, results in memory leak
}
```

Each time `Factory#create` is called from Ruby, a new C++ instance of MyClass will be created. Using Rice's default rules, this will result in a memory leak because those instance will never be freed.

```ruby
1_000.times do
  my_class = Factory.create
end
```

To fix this, you need to tell Rice that it should take ownership of the returned instance:

```cpp
define_function("create", &Factory::create, Return().takeOwnership());
```

Notice the addition of the `Return().takeOwnership()`, which creates an instance of the Return class and tells it to take ownership of the instance returned from C++.

## Ruby to C++

Sometimes it is necessary to tie the lifetime of one Ruby object to another. This often times happens with containers. For example, imagine we have a `Listener` and a `ListenerContainer` class.

```cpp
class Listener
{
};

class ListenerContainer
{
  public:
    void addListener(Listener* listener)
    {
      mListeners.push_back(listener);
    }

    int process()
    {
      for(const Listener& listener : mListeners)
      {
      }
    }

  private:
    std::vector<Listener*> mListeners;
};
```

Assuming these classes are wrapped with Rice, the following code crash:

```ruby
@handler = ListenerContainer.new
@handler.add_listener(Listener.new)
GC.start
@handler.process !!!! crash !!!!!
```

The Ruby garbage collector will notice that the `Listener.new` object is orphaned and will free it. That it turn frees the underlying C++ Listener object resulting in a crash when `process` is called.

To prevent this, we want to tie the lifetime of the Ruby listener instance to the container. This is done by calling `keepAlive()` in the argument list:

```ruby
define_class<ListenerContainer>("ListenerContainer")
  .define_method("add_listener", &ListenerContainer::addListener, Arg("listener").keepAlive())
```

With this change, when a listener is added to the container, the container keeps a reference to it and will call `rb_gc_mark` to keep it alive. This is exactly the same thing Ruby's collection classes, such as Arrays and Hashes, do. The `Listener` object will not be freed until the container itself goes out of scope.

The container also keeps the reference if the method throws an exception, because the method may have stored the listener before that.

### Limitation: Removing Objects from Containers

It is important to understand that `keepAlive` references are **not** released when objects are removed from containers. The reference persists until the container itself is garbage collected.

For example:

```ruby
container = ListenerContainer.new
listener = Listener.new
container.add_listener(listener)    # keepAlive stores reference
container.remove_listener(listener) # reference is NOT removed
listener = nil
GC.start
# The original Listener is still alive, held by container's keepAlive list
```

This is a known trade-off shared by similar libraries like pybind11. Properly tracking removals would require intercepting every removal operation (erase, pop, clear, etc.) and maintaining a more complex reference tracking system.

In practice, this means containers using `keepAlive` may hold references to objects longer than strictly necessary. If this causes memory pressure in your application, consider alternative approaches such as transferring ownership to C++ via `takeOwnership()` instead.

Another example is when a returned object is dependent upon the original object. For example:

```cpp
class Column;

class Database
{
public:
  Database()
  {
    // connect to Database
  }

  ~Database()
  {
    // disconnect from database
  }

  Column getColumn(uint32_t index)
  {
     return Column(*this, index);
  }

  std::string lookupName(uint32_t index)
  {
    return some_name;
  }
};

class Column
{
public:
  Column(Database& database, uint32_t index): database_(database), index_(index)
  {
  }

  Column getName()
  {
    return this->database_.lookupName(this->index_);
  }

private:
  Database& database_;
  uint32_t index_;
};
```

Assuming these classes are wrapped with Rice, then the following Ruby code will crash:

```ruby
def get_column(column_index)
  database = Database.new(...)
  column = database.get_column(column_index)
end

column = get_column(0)
puts column.name
```

The problem is that the instance of the Database class created in `get_column` will likely be garbage collected when the method returns. As a result, when `Column#name` is called it will have a dangling reference to the no longer valid database object.

Obviously this code could be rewritten to make sure the database object remains alive throughout the program. Alternatively, you can tell Rice that to tie the lifetime of the Database object to the Column object so that it will not be freed until the Column is freed:

```ruby
define_class<Database>("Database")
  .define_method("get_column", &Database::getColumn, Return().keepAlive())
```

`Return().keepAlive()` is also supported for attributes. When an attribute is a C++ object, Rice returns a reference to it instead of a copy. That reference is no longer valid once the object that the attribute belongs to is freed. For example:

```cpp
class Engine
{
public:
  int power = 5;
};

class Car
{
public:
  Engine engine;
};
```

To keep a car alive for as long as Ruby uses its engine, add `Return().keepAlive()` to the attribute:

```cpp
define_class<Engine>("Engine")
  .define_attr("power", &Engine::power);

define_class<Car>("Car")
  .define_constructor(Constructor<Car>())
  .define_attr("engine", &Car::engine, AttrAccess::Read, Return().keepAlive());
```

The following Ruby code is now safe, even though nothing else refers to the car:

```ruby
engine = Car.new.engine
GC.start
puts engine.power
```

If a method returns a Ruby `Array` or `Hash`, then `Return().keepAlive()` applies to the C++ objects it contains. Each of them keeps the object that returned the `Array` or `Hash` alive.

`Return().keepAlive()` has no effect when a method returns any other builtin type, such as an integer or string. It also has no effect when a method returns a reference or pointer to a Rice `Object`, or to one of its subclasses such as `Array`, because the Ruby object already exists and does not depend on its owner.

If a method returns a stored `Object` by value, do not use `Return().keepAlive()`. The owner keeps the Ruby object alive, so if the Ruby object also keeps the owner alive then neither is ever freed.

## C++ Referencing Ruby Objects

When referencing Ruby objects from C++, you need to let Ruby know about them so they are not prematurely garbage collected.

There are several ways this can happen:

### Stack

If you are working with VALUEs or Objects stored on the stack, the Ruby garbage collector will try to find them automatically. However, optimizing compilers may prevent them from doing so. Thus you may need to use Ruby's [RB_GC_GUARD](https://docs.ruby-lang.org/en/3.2/extension_rdoc.html#label-Appendix+E.+RB_GC_GUARD+to+protect+from+premature+GC) macro

### Heap

If a C++ object holds a Ruby VALUE and that C++ object is *not* wrapped by Ruby (i.e., it's allocated on the heap or is a standalone object), use [`Rice::Pin`](../cpp_api/pin.md) to prevent the garbage collector from collecting the Ruby object.

```cpp
class Container
{
public:
  Container(VALUE value) : pin_(value) {}
  VALUE value() const { return pin_.value(); }

private:
  Rice::Pin pin_;
};
```

#### Copy Semantics

`Pin` uses shared ownership internally. When you copy a `Pin`, both copies share the same underlying GC anchor:

```cpp
Pin pin1(some_value);
Pin pin2 = pin1;       // pin1 and pin2 share the same anchor

VALUE value = pin1.value();
VALUE same_value = pin2.value();
```

This is useful when multiple C++ objects need to reference the same Ruby object. For the full API, see the dedicated [`Pin`](../cpp_api/pin.md) reference.

#### When to Use Pin vs ruby_mark

Use `Pin` when:
* The C++ object is **not** wrapped by Ruby (e.g., created with `new` in C++, stored in a global, or part of a C++ library's internal data structures)
* You want self-contained protection without manual GC registration

Use `ruby_mark` (see below) when:
* The C++ object **is** wrapped by Ruby via `Data_Type`
* Ruby owns the C++ object and will call the mark function during garbage collection

### Member Variables

If you create classes or structures that reference Ruby objects, you need to implement a custom `ruby_mark` function:

```cpp
class MyClass
{
  VALUE value_;
}

namespace Rice
{
  template<>
  ruby_mark(const MyClass* myClass)
  {
    rb_gc_mark(myClass->value_);
  }
}

Data_Type<MyClass> class = define_class<MyClass>("MyClass")
          .define_constructor(Constructor<MyClass>());
```
