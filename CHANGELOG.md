# Changelog

## 4.13.0 (Unreleased)

This release fixes many crashes, memory leaks and object lifetime bugs. A few methods behave differently, so please see the [migration guide](https://ruby-rice.github.io/rice/migration/).

### Ruby and Compiler Support

* Support Ruby 4.1. Ruby 3.2 is no longer tested
* Fix compiling with MSVC when Ruby was built with clang-cl
* Support `String` and `Array` lengths larger than 2GB with MSVC and Ruby 4.1
* Include `<algorithm>` and `<exception>` in `rice.hpp`, so that they are also in the combined header (#408)
* Test C++20 and C++23, and test with Clang on Linux

### C++ API

* `Array`, `Hash` and `Struct` elements are now Objects, so `array[0].call("upcase")`, `if (hash["key"])` and `std::cout << array[0]` work
* Fix assigning one `Array` or `Hash` element to another, such as `array[0] = array[1]`
* Fix assigning `Struct` members, such as `point["x"] = 9`
* Support `std::sort`, `std::reverse` and `it++` with `Array` iterators
* Support `operator[]` on a `const Hash` and a `const Struct::Instance`
* Support comparing an `Object` to a `VALUE` with `==` and `!=`
* Convert `const char*` variables used as `Array`, `Hash` or `Struct` elements to strings
* Convert strings passed to a `Symbol` parameter (#508)

### Object Lifetimes

* Keep collections alive while Ruby uses their elements. This includes elements returned by `each`, `to_a`, `to_h`, `values`, `pop` and `delete`
* Keep the elements of a `std::set` alive when using `&`, `|`, `-`, `^` and `merge`
* Keep the memory used by `Buffer#data` and `vector.data` alive
* Support `Return().keepAlive()` for attributes (#440) and for methods that return an `Array` or `Hash` (#441)
* Support `ReturnBuffer().keepAlive()`
* Ignore `Return().keepAlive()` when a method returns `nil` or a plain Ruby value, instead of raising an exception
* Keep arguments marked with `keepAlive()` alive when the C++ function throws an exception (#185)
* Fix returning the wrong object from the instance registry when two C++ objects have the same address (#444)
* Fix returning the Ruby object of a C++ object that was freed when a new one has the same address (#502)
* Fix freeing a C++ object twice because the instance registry lost track of its owner

### Crashes

* Fix using a `Director` object that is returned from C++ (#501)
* Fix calling base class methods when the base class is not at the start of the derived class, which happens with multiple inheritance. Previously this read the wrong memory (#492)
* Fix calling C++ functions that take a reference to a pointer, such as `MyClass* const&`
* Fix `vector.delete_at` and `vector[start, length]` with indexes and lengths that are out of range
* Fix `vector.pop` when the vector is empty and its elements cannot be copied (#499)
* Fix `size` on enumerators of subclasses
* Fix passing built-in Ruby objects, such as a `Thread`, to `void*` parameters
* Fix functions that use `NoGVL()` and throw an exception
* Fix calling a `std::function` that was created in Ruby and is stored by C++ (#496)
* Fix callbacks that use enums, `long` or `short`. Callbacks that use unsupported types now raise an exception
* Fix calling a copy of a proc that was returned by C++ (#497)
* Convert null function pointers to and from `nil` (#498)
* Fix converting a null `std::string*`. It is now `nil`
* Fix passing empty smart pointers to methods that take a reference or value. It now raises an `ArgumentError`
* Fix returning a `std::variant` that contains a pointer, which freed an object owned by C++
* Fix returning a `std::tuple` that contains a pointer, which freed an object owned by C++ (#494)
* Fix creating a `Buffer<std::string*>` from an array
* Check the index passed to `Buffer#[]` for pointers, such as `Buffer<int*>` (#509)
* Fix marking objects whose class is no longer bound
* Fix returning a `std::complex` during garbage collection (#503)
* Fix `std::unique_ptr#reset`, which freed the object twice
* Raise an `ArgumentError` when an object is given to C++ twice. Previously it was freed twice (#495)
* Fix writing to destroyed `Data_Type` instances

### Memory Leaks

* Fix memory leak of every object that uses a `Director`. This started in version 4.11.0 (#500)
* Fix memory leak when no overload or `std::variant` type matches the arguments (#439)
* Fix memory leaks in `Buffer`
* Fix memory leak when a collection of Ruby objects, such as `std::vector<Object>`, contains wrapped C++ objects
* Fix memory leak when a string that contains a null byte is passed to a `char*` parameter

### Collections and Buffers

* Support passing `nil` to pointers to STL containers, such as `std::vector<int>*` (#507)
* Support `count` with an argument or a block
* Support maps with pointer keys
* Support STL classes that contain `const char*`
* Support returning pointers to Ruby objects, such as `Hash*` and `String*`
* Fix `first`, `last` and `[]` for vectors of `std::optional`, `std::variant`, `std::string_view` and `Object`
* Fix `vector.insert` at the start and end of a vector
* Fix `push`, `insert` and `[]=` on a vector, which emptied the Ruby object that was added (#493)
* Fix `std::set` comparisons of equal sets and add `<=` and `>=`
* Return the set from `std::set#merge`
* Fix references returned by `std::set#to_a` (#454)
* Return a copy of the memory from `Buffer#bytes`
* Write strings that contain a null byte to a `std::ostream` (#510)
* Fix the size of buffers created from strings
* Fix buffers of `long double`, `bool` and pointers

### Smart Pointers

* Support passing `std::shared_ptr` and `std::unique_ptr` to methods that take the object they manage, including pointer parameters, overloaded methods and smart pointers that were created in Ruby
* Support custom smart pointers by specializing `detail::is_smart_pointer_v`

### Other

* Support comparing an enum with `nil` and other types (#504)
* Support values larger than 32 bits in `Enum.from_int` (#505)
* Return the number from `Enum#to_s` if a value has no name. Previously this broke `Enum.values` (#506)
* Rethrow C++ exceptions from `detail::protect`
* Fix `respond_to?` on smart pointers
* Fix `rice-rbs` when given a relative path
* Make `Init_Module_Registry` and `Init_Type_Registry` inline
* Move the documentation to https://ruby-rice.github.io/rice

## 4.12.0 (2026-04-09)

### Bug Fixes

* Fix undefined behavior when deleting polymorphic classes with non-virtual destructors
* Fix overload resolution to prefer `T&` or `const T&` over `T&&` after perfect forwarding changes
* Fix `Reference<T>` constructor overload resolution so forwarded arguments bind to the typed overload instead of falling through to `Reference(VALUE)`
* Reject incomplete `std::unique_ptr` bindings at compile time

### Enhancements

* Forward `Object::call` arguments without copying
* Forward Rice constructor rvalue arguments
* Forward `std::function` callback arguments
* Add support for `To_Ruby<T&>` for types missing it
* Allow raw Ruby procs and lambdas to convert directly to `std::function` parameters while keeping the callable alive with `Pin`
* Only define equality-based STL container methods when the contained type supports C++ equality comparison

## 4.11.5 (2026-03-24)

### Bug Fixes

* Fix Valgrind invalid reads caused by stale GC root addresses (#399)
* Fix `rb_gc_register_address()` triggering GC before Anchor stores heap object — use `RB_GC_GUARD` to keep VALUE alive
* Fix gem packaging warning

## 4.11.4 (2026-03-13)

### Bug Fixes

* Fix memory leak (#397)

## 4.11.3 (2026-03-11)

### Bug Fixes

* Fix C++20 compilation error with `std::ostringstream::str` overload (#395)
* Add `function_traits` specializations for ref-qualified member functions (`&`, `const&`)

### Enhancements

* Support C++20 and C++23 compilation
* Make C++ standard version configurable via `--with-cxx-standard` in mkmf-rice
* Add `/Zc:__cplusplus` to MSVC build flags
* Add CMake-based CI job testing C++17, C++20, and C++23
* Add test case for function pointer struct attributes
* Add support for `std::shared_ptr<const T>`
* Add support for `std::unique_ptr<const T>`
* Add support for non-constructible objects in std::pair, std::map, std::multimap
* Add support for wrapping pointers to abstract types that cannot be created nor destroyed
* Fix converting std::nullptr_t to Ruby

## 4.11.2 (2026-02-21)

### Enhancements

* Add support for `long double`
* Improve support for references to incomplete types

## 4.11.1 (2026-02-18)

### Enhancements

* Be more lenient on wrapp Qnil values in the C++ API

## 4.11.0 (2026-02-17)

This release focuses on improving memory management.

### Enhancements

* C++ API is now GC safe
* C++ API wrappers no longer default to rb_cObject, avoiding unintended Object changes
* Enable Instance Registry for Ruby owned C++ objects to avoid double frees

### Breaking Changes

* `InstanceRegistry.isEnabled` (boolean) has been replaced by an `InstanceRegistry.isEnabled` which is an enum (`Off`, `Owned`, `All`).
* `InstanceRegistry` now defaults to `Owned` - previously it was disabled. The goal of this change is to ensure C++ objects owned by Ruby are only wrapped once to avoid double free errors.
* `Object()` now defaults to `Qnil` instead of `rb_cObject`. This avoids accidentally manipulating `rb_cObject` when a wrapper is not explicitly initialized. Calling methods on wrappers that point to `Qnil` will generally raise an exception. Use `object.is_nil()` to check for `nil` before using a wrapper as a receiver.
* C++ API wrappers now store their Ruby `VALUE` in a `Pin` instead of a raw `VALUE` field. Previously, wrappers were not GC-safe and Ruby could reclaim wrapped objects while C++ still referenced them. This is now fixed, and wrappers such as `Object` can be stored safely in containers like `std::vector`.
* The global `Object` constants (`Rice::Nil`, `Rice::True`, `Rice::False`, `Rice::Undef`) have been removed.
* `Object::test()` has been removed. Use `operator bool()` or `is_nil()` depending on the desired semantics.
* Remove `Builtin_Object` since it didn't serve a useful purpose

## 4.10.0 (2026-02-07)

### Enhancements

* Ruby 4.0 support
* Support incomplete types (PIMPL/opaque handle patterns). Rice now uses `typeid(T*)` for forward-declared types that are never fully defined.
* Support `noexcept` functions, static members, and static member functions
* Support for `Buffer<void*>` and `Pointer<void*>`
* Add `std::function`. Ruby procs, lambdas, and blocks can be wrapped in `std::function` objects and passed to C++ methods. C++ functions returning `std::function` are automatically wrapped.
* Add `std::ostream`, `std::ostringstream`, and `std::ofstream`. Ruby can write to C++ streams and pass them to C++ functions. Standard streams are exposed as `Std::COUT` and `Std::CERR`.
* Support verifying arrays of non-fundamental types (e.g., `MyClass[2]`)
* Delegate method calls for smart pointers to their wrapped objects via method_missing?
* Refactor type handling by merging `TypeMapper` into `TypeDetail` and simplifying class hierarchy
* Greatly simplify define_attr

### Breaking Changes

* `Address_Registration_Guard` has been replaced by `Pin`. If you are using `Address_Registration_Guard`
  to protect Ruby VALUEs from garbage collection, update your code to use `Pin` instead:

  Before:
  ```cpp
  VALUE value_;
  Address_Registration_Guard guard_;
  MyClass() : value_(rb_str_new2("test")), guard_(&value_) {}
  ```

  After:
  ```cpp
  Pin pin_;
  MyClass() : pin_(rb_str_new2("test")) {}
  VALUE getValue() { return pin_.get(); }
  ```

  `Pin` is self-contained and provides `get()` and `set()` methods to access the pinned VALUE.

* Rice converts Ruby blocks to procs. Thus if you have a method that expects a block, you must add
  a VALUE parameter and tell Rice it is a value. For example:

  ```cpp
  define_method("my_method", [](VALUE self, VALUE proc)
  {
  }, Arg("proc").setValue())
  ```

  Think of this as similar to how you would capture a block in Ruby using the &block syntax.

* The `Data_Type<T>::define()` method has been removed. See the [Class Templates](bindings/class_templates.md) documentation for the recommended approach.

## 4.9.1 (2026-01-04)

This release focuses on improving memory management for STL containers and attribute setters.

### Enhancements

* Support `takeOwnership` and `keepAlive` when setting attributes via `Arg("value").takeOwnership()` and `Arg("value").keepAlive()`
* Add `Arg` parameter names to all STL container methods for keyword argument support
* Add `keepAlive` support for STL container operations (vector push/insert, set insert, map/multimap store)
* Add `keepAlive` for map/unordered_map/multimap keys to prevent GC of pointer-type keys

### Fixes

* Fix error when multiple overloaded methods take different types of vectors
* Fix type unknown errors when using `std::shared_ptr` with g++
* Fix CMake `_Ruby_DLEXT` variable type (string, not path)
* Fix crash caused by static variable in keepAlive implementation
* Fix incorrect attribute overloading behavior

## 4.9.0 (2026-01-01)

This release revamps smart pointer support for `std::shared_ptr` and `std::unique_ptr`.

Rice now always creates wrapper classes for smart pointers under the `Std` module (e.g., `Std::SharedPtr≺MyClass≻`, `Std::UniquePtr≺MyClass≻`). These wrapper classes expose methods like `empty?`, `get`, `swap`, and for shared_ptr, `use_count`. Methods defined on the managed type are automatically forwarded to the wrapper class using Ruby's `Forwardable` module.

This change is backwards compatible for Ruby code but not C++ code. If you have implemented your own Smart Pointer wrapper then please read the Smart Pointer documentation for more information on how to update it.

## 4.8.0 (2025-12-29)

This release focuses on making Rice easier to use.

### Enhancements

* Compilation times are approximately 2x faster than version 4.7
* Compiled library sizes are about 30% smaller
* Improved keyword argument support
* Improved method override support
* Improved CMake support
* Improved rbs generation support
* Improved api documentation generation support
* Expanded and improved documentation
* Enum values can now be compared against their underlying type (e.g., `Season::Red == 0`)
* STL containers now support `==` and `eql?` for equality comparison
* Automatic creation of `std::shared_ptr<T>` Ruby classes
* Support for C++ references in callbacks
* Array class now supports random iterators
* Fixed Ruby detection for Homebrew installations on macOS
* Added support for references to fundamental types

### Breaking Changes

* `Return().isBuffer()` is replaced by `ReturnBuffer()`
* `Arg("").isBuffer()` is replaced by `ArgBuffer("")`
* `Function().noGVL()` is replaced by `NoGvL()`
* `is_convertible` methods must now return a `double` instead of a `Convertible` enum
* All function/method parameter default values are verified. You may see errors like "ArgumentError: Type is not registered with Rice" or "Invalid AnyCast". In either case, make sure to check that specified default values are correct.

## 4.7.1 (2025-10-28)

### Enhancements

* Update overload resolution to take into account function arguments that are tagged as buffers via Arg("").setBuffer().
* Make second parameter optional for Array#push and update docs
* Remove ostruct runtime dependency

## 4.7.0 (2025-10-22)

### Enhancements

* Refactor Native wrappers - functions, methods, attributes and procs - to enable introspection API
* Introduce Pointer<T> class to wrap pointers to fundamental types and arrays.
* Add new methods Arg#setBuffer and Return#setBuffer to indicate that a C++ pointer references an array of objects versus a single object
* Add a new Introspection API that exposes Rice internals to Ruby
* Using the Introspection API, add support for generating RBS files for extensions. See bin/rice-rbs.rb
* Using the Introspection API, add support for generating Markdown documentation for extensions. See bin/rice-doc.rb
* Don't create attribute writers for const attributes
* Support attribute setters for Enums
* Support wrapping std::vector<std::unique_ptr<T>>
* Update Array#push to not always copy C++ instances. This lays the foundation for extracting references and pointers from tuples, variants and optionals.
* Add very basic support for creating std::filesystem::path instances
* Remove toy samples and test libraries. These will be replaced by a new gem that wraps the BitMapPlusPlus library (https://github.com/baderouaich/BitmapPlusPlus)
* Add support for std::runtime_error since some libraries use that as a base exception class (thus when Rice wraps custom exceptions it also needs to wrap the base class)
* Improve std::vector indexing to more closely match Ruby for negative index values
* Correctly encode UTF8 Ruby class names in exception messages
* Add support for disabling Ruby's global interpreter lock (GIL) when calling native functions

### Breaking Changes

* Custom implementations of From_Ruby must include a custom constructor:
    ```cpp
    explicit From_Ruby(Arg* arg)
   ```
* Custom implementations of To_Ruby must include a custom constructor:
    ```cpp
    explicit To_Ruby(Return* returnInfo)
   ```
* You can no longer pass a Buffer<T> to an API that takes a pointer. Instead use Buffer<T>#data or Buffer<T>::release
* The Rice_Init method has been removed.
* Array#push requires a second argument.

## 4.6.1 (2025-06-25)

* Improve attribute handling. Correctly deal with non-copyable/assignable attributes and return references instead of copies of objects
* Improve Buffer implementation to deal with 4 cases:
	- array of fundamental types (int*)
	- array of pointers fundamental types (char**)
	- array of objects (someInstance*)
	- array of pointers of objects (someInstance**)
* Implement Buffer#to_s
* Fix header check on Ubuntu 22.04

## 4.6.0 (2025-06-09)

Rice 4.6 is a major release that adds significant new functionality based on wrapping the OpenCV library, including:

* Add a new Buffer class to provide Ruby API support for pointers sent to or returned by C++
* Support C style out parameters
* Support C style arrays
* Rewrite keyword arguments
* Rewrite default value handling allowing the removal of a lot of boilerplate
* Add support for std::multimap
* Add support for std::set
* Add support for std::tuple
* Add support for smart pointers (shared_ptr, unique_ptr) to fundamental types (void, int, etc)
* Improve std::variant support
* Update is_convertible documentation
* Fix missing version.rb file in gemspec
* Add C++ preprocessor defines for Rice version
* Include Rice::VERSION in published gem
* Moved auto-generated C++ STL classes (std::vector, std::map, etc.) from the module Rice::Std module to Std module
* Make Rice const aware to improve overload method support
* Improve error messages when Rice cannot determine what overloaded method to call
* Improve handling of unbound Data_Type instances to avoid crashes when initializing global static variables of type Data_Type<T>
* Make Enums more useful by adding coerce method to enable stringing together bitwise operators - for example Season::Winter | Season::Spring | Season::Summer.

## 4.5 (2025-02-09)

Rice 4.5 is a major release that adds significant new functionality, including:

* Support method overloading
* Support constructor overloading
* Support rvalues
* Support using keyword arguments in Ruby to call C++ methods
* Support C style callbacks, including adding a new define_callback method
* Support wrapping C/C++ functions as Ruby procs
* Support calling methods that take pointers
* Add Data_Type#define method to more easily support C++ template classes
* Adds #define_constant method
* Be more flexible on type verification by not throwing errors until all classes/methods have been defined and also allow a error message to be printed instead of thrown
* Add ability to transfer ownership of Ruby created objects to C++ (useful for sending wrapped pointers to APIs that take smart pointers)
* Add support for *char
* Add support for **char
* Improve C++ exception handling when called from Ruby
* Improve handling of Ruby exceptions
* Update std::variant to support references
* Split NativeAttribute support to NativeAttributeGet and NativeAttributeSet
* Create base class for Native classes (NativeFunction, NativeIterator, NativeAttributeGet, NativeAttributeSet - make the type registry easier to deal with (thus using type erasure like the Wrapper classes do).
* Support Ruby 3.4
* Lots of documentation additions and updates
* Updated FindRuby to support rbenv (this change is also merged upstream to CMake)

This release also improves STL support by adding:

* std::exception
* std::exception_ptr
* std::monostage
* std::shared_ptr<void>
* std::type_index
* std::type_info
* std::vector<bool>

Please see the migration guide for updating your bindings for version 4.5

## 4.3.3 (2024-10-19)

* Fix complication issue on Ubuntu 20.04 and GCC 9.

## 4.3.2 (2024-10-18)

* Improve NativeRegistry to reduce possible hash collisions and weird "bad any cast" errors.

## 4.3.1 (2024-3-16)

* Update links and related references to the new repo and docs location: ruby-rice.github.io.

## 4.3 (2024-2-25)

* Add support for STL containers that contain pointers
* Add support for std::string_view
* Fix handling of std::shared_ptr that resulted in moving them instead of copying them
* Fix container iteration so elements are passed by reference and not copied
* Avoid unnecessary copies when creating Rice::Identifiers and Rice::Symbols

## 4.2.1 (2024-1-20)

* Support systems who use `#include <experimental/filesystem>` over `#include<filesystem>`. See [#197](https://github.com/jasonroelofs/rice/issues/197) and [#201](https://github.com/jasonroelofs/rice/pull/201)

## 4.2 (2024-1-10)

* Support Ruby 3.3.0.
* Split Object.call to an explicit Object.call_kw for calling methods expecting keyword arguments.
* Previously, if a wrapper used `keepAlive` on an argument or return value that was itself a Rice type, calling said method would segfault. We've now added an explicit exception to be thrown in this case, prevending the segfault and providing guidance on what was wrong and how to fix it. See [#193](https://github.com/jasonroelofs/rice/pull/193) and [#194](https://github.com/jasonroelofs/rice/pull/194)
* Fix wrapping of std::shared_ptr to properly take default arguments into account.

## 4.1 (2023-4-21)

Rice 4.1 builds on the 4.0 release and has a number of improvements that both polish Rice and extend its functionality. However, there are three incompatibilities to know about:

* Exception handlers are now registered globally versus per module. This requires updating code that calls Class#add_handler to use register_handler instead.
* Rename Arg#isValue to Arg#setValue and then Arg#getIsValue to Arg#isValue
* Rename Return#isValue to Return#setValue and Return#getIsValue to Return#isValue

New or improved functionality includes:

* Add support for std::map, std::unordered_map, std::variant, std::monostate and std::reference_wrapper
* Enable calling of C++ member functions that are defined in ancestor classes
* Make it easy to wrap C++ iterators like std::vector begin and end
* Enable creating enumerators for C++ collections like std::vector and std::map
* Enable calling more Ruby API methods including those with a variable number of parameters such as rb_yield_values
* Add additional C++ to Ruby exception mappings (for example, std::system_error to SystemCallError)
* Updated documentation, including new pages for instance tracking, iterators, exceptions and newly supported STL classes
* Add support for calling Ruby methods with keywords from Rice::Object and its descendants
* Automatically translate C++ character arrays that start with colons to symbols (ie, ":mysymbol") when sending them to Ruby
* Add a constructor for Rice::Module that takes a name, to enable code like Module("Kernel")
* Fix comparison methods in Rice::Object, such as Object#is_equal, to return the correct result
* Fix various compiler warnings
* Remove deprecated APIs
* Remove support for Ruby 2.5 and 2.6 which are officially out of support
* Add support for building tests with CMake
* And lots of other fixes and code improvements

Rice also includes experimental support for instance tracking so that Rice maps the same C++ instance to the same Ruby instance each time it is passed to Ruby. See the documentation for more information.

## 4.0 (2021-4-8)

Rice 4.0 is a significant change from 3.0 and has multiple backwards-incompatible
changes. Rice 4.0 no longer requires pre-compilation and is now a header-only library,
delivered as a combined header file.

For migrating from 3 to 4, see [the migration guide](https://ruby-rice.github.io/4.x/migration.html).

There are a ton of changes, but some of the most important ones:

* Header only! `#include <rice/rice.hpp>`
* Requires C++17 or later
* Brand new, expanded documentation
* [Built-in STL support](https://ruby-rice.github.io/4.x/stl/stl.html)
* And so much more. See the documentation for more details.

## 3.0 (2021-1-8)

* Now requires a compiler supporting for C++14 or later
* Drop support for Ruby 2.4. Supported versions are now 2.5 through 3.0.
* Fix build issue on macOS Big Sur
* Fix a data corruption issue with `Rice::Exception::what`.
* Move CI from Travis to GitHub Actions. Now also able to verify Windows builds!

## 2.2.0 (2020-1-10)

* Deprecate support for Rubies older than 2.4
* Provide a few more built-in to_ruby/from_ruby conversions
* Fix compilation error when building under Ruby 2.7.0

## 2.1.3 (2019-2-28)

* Don't lock down HAVE_CXX11 on the Rice build itself.

## 2.1.2 (2017-11-20)

* Fix defining custom `begin` and `end` methods on an `Iterator`

## 2.1.1 (2020-1-10)

* Support Ruby 2.4
* Re-enable Rice::Enum#hash to support putting Enums in Hashes

## 2.1.0 (2016-1-1)

* Fix compliation issues related to g++ and Ruby 2.3.0.
  To do this, I had to remove Array::to_c_array which was exposing the internals of a
  Ruby RArray type to the system. This is not something that we should support going forward
  as these internals are going to change.

## 2.0.0 (2015-11-27)

* Deprecated all versions of Ruby < 2.0
* Removed Rice::VM.
  Unsure if this class is even used anywhere and it felt strange to be
  able to load up a Ruby interpreter inside of Ruby. If you need it, it's
  two files that I can easily make available in a gist.
* Improve build process across architectures and future changes.
  Included some extra warnings for XCode updates on Mac OS X.
* Confirmed that Rice definitely does not work on static Ruby builds,
  but that seems to be more because newer Ruby versions don't have good static builds.
  Thanks to @Kagetsuki for his help tracking down what's going on here.

## 1.7.0 (2015-1-6)

* Ruby 2.2 support.
  Potential breaking changes. Ruby 2.2 removed RHash as a public accessible struct
  and as such I changed all of the Builtin_Objects to work directly off of RObject
  instead of the specifics (RArray, RStruct, RString, etc). If you've been using these
  objects directly I recommend using either the Rice API or Ruby's CAPI instead for
  future compatibility.

## 1.6.3 (2014-12-18)

* Fix complication issue on some 64-bit *nix systems

## 1.6.2 (2014-5-5)

* Oops! Missed new file in the gemspec

## 1.6.1 (2014-5-5)

* Support C++x11 uniqe_ptr over auto_ptr
* Fix some warnings

## 1.6.0 (2014-2-3)

* Ruby 2.1 support -- Thanks Chai Zhenhua
* Methods and Constructors have correct method access specifiers [#57]
* Clean up some 64-bit compiler warnings

## 1.5.3 (2013-10-14)

* Fix signed / unsigned compiler warning with Hash#each
* Fix compilation on clang 5 (Xcode 5)

## 1.5.2 (2013-10-5)

* Update build system to remove deprecation warnings and allow easier building
* Fix String to work as a parameter in a wrapped method (#59)
* Update documentation a bit

## 1.5.1 (2013-5-2)

* Doc string fix

## 1.5.0 (2013-5-1)

* Ruby 2.0 compatability
* Bug fixes

## 1.4.3 (2011-10-9)

* Various build configuration fixes

## 1.4.0 (2010-8-30)

* Fully compatible with Ruby 1.9.2
* Constructor supports default arguments
* Ability to define implicit casting through define_implicit_cast
* Fixed a few memory-related issues
