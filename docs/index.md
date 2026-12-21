# Introduction

Rice is a C++ 17 header-only library that serves dual purposes. First, it makes it much easier to create Ruby bindings for existing C++ libraries. Second, it provides an object-oriented interface to Ruby's C API that makes it easy to embed Ruby and write Ruby extensions in C++.

Rice is similar to [Boost.Python](https://github.com/boostorg/python) and [pybind11](https://github.com/pybind/pybind11) in that it minimizes boilerplate code needed to interface with C++. It does this by automatically determining type information allowing Ruby objects to be converted to C++ and vice versa.

Rice provides:

* A C++ based syntax for wrapping and defining classes
* Automatic type conversions between C++ and Ruby
* Automatic exception handling between C++ and Ruby
* Smart pointers for handling garbage collection
* A C++ API to wrap Ruby's C API

Rice is also part of a larger [ecosystem](ecosystem.md) of tools that together provide a complete pipeline from C++ headers to documented, type-annotated Ruby gems.

## Project Details

Source code is hosted on GitHub: <https://github.com/ruby-rice/rice>

Bug tracking is also hosted on GitHub: <https://github.com/ruby-rice/rice/issues>

API documentation: <https://ruby-rice.github.io/rice/>

## Example Project

For a complete, real-world example of a Rice extension, see [BitmapPlusPlus-ruby](https://github.com/ruby-rice/BitmapPlusPlus-ruby). This gem provides Ruby bindings for a C++ image manipulation library and demonstrates many Rice features including:

- Constructor overloading
- Operator exposure
- STL integration
- Iterator support
- Exception handling

The well-commented binding code makes it a valuable learning resource for developers building their own C++ extensions.

## Talks and Articles

- [RubyKaigi talk about Rice](https://cfis.savagexi.com/2026/04/23/rubykaigi-talk-about-rice/) - "Building a Modern Ruby <-> C++ Toolchain", presented at RubyKaigi 2026 in Hakodate
- [A Journey from Pybind11 Envy to Wrapping OpenCV](https://cfis.savagexi.com/2026/01/04/a-journey-from-pybind11-envy-to-wrapping-opencv/) - How wrapping OpenCV drove Rice's recent evolution

## Next Steps

- [Installation](installation.md) - How to install Rice
- [Tutorial](tutorial.md) - Get started with Rice
