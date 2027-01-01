#include "unittest.hpp"
#include "embed_ruby.hpp"
#include <rice/rice.hpp>
#include <rice/stl.hpp>

#include <optional>

using namespace Rice;

TESTSUITE(Optional);

namespace
{
  class MyClass
  {
  public:
    std::optional<std::string> optionalReturn(bool flag)
    {
      if (flag)
      {
        return std::string("Here is a value");
      }
      else
      {
        return std::nullopt;
      }
    }

    int optionalArgument(std::optional<int32_t> data)
    {
      return data ? data.value() : 7;
    }

    std::optional<double> optional_ = std::nullopt;
  };
}

Class makeOptionalClass()
{
  return define_class<MyClass>("MyClass").
    define_constructor(Constructor<MyClass>()).
    define_method("optional_return", &MyClass::optionalReturn).
    define_method("optional_argument", &MyClass::optionalArgument).
    define_attr("optional_attr", &MyClass::optional_);
}

SETUP(Optional)
{
  embed_ruby();
  makeOptionalClass();
}

TEARDOWN(Optional)
{
  Data_Type<MyClass>::unbind();
  rb_gc_start();
}

TESTCASE(OptionalReturn)
{
  Module m = define_module("Testing");
  Object myClass = m.module_eval("MyClass.new");

  Object result = myClass.call("optional_return", true);
  ASSERT_EQUAL("Here is a value", detail::From_Ruby<std::string>().convert(result));

  result = myClass.call("optional_return", false);
  ASSERT(result.is_nil());
}

TESTCASE(NulloptToRubyReference)
{
  const std::nullopt_t& nullopt = std::nullopt;
  using To_Ruby_T = detail::remove_cv_recursive_t<decltype((nullopt))>;

  VALUE result = detail::To_Ruby<To_Ruby_T>().convert(nullopt);
  ASSERT_EQUAL(Qnil, result);
}

TESTCASE(CharPointers)
{
  Module m = define_module("Testing");
  m.define_module_function("optional_char_pointer", []()
  {
    return std::optional<const char*>("text");
  });

  String result = m.call("optional_char_pointer");
  ASSERT_EQUAL("text", result.str());
}

TESTCASE(OptionalArgument)
{
  Module m = define_module("Testing");
  Object myClass = m.module_eval("MyClass.new");

  Object result = myClass.call("optional_argument", 77);
  ASSERT_EQUAL(77, detail::From_Ruby<int32_t>().convert(result));

  result = myClass.call("optional_argument", std::nullopt);
  ASSERT_EQUAL(7, detail::From_Ruby<int32_t>().convert(result));
}

TESTCASE(OptionalAttribute)
{
  Module m = define_module("Testing");
  Object myClass = m.module_eval("MyClass.new");

  Object result = myClass.call("optional_attr");
  ASSERT(result.is_nil());

  result = myClass.call("optional_attr=", 77.7);
  ASSERT_EQUAL(77.7, detail::From_Ruby<double>().convert(result));

  result = myClass.call("optional_attr=", std::nullopt);
  ASSERT(result.is_nil());
}

namespace
{
  // Stores an array that contains a wrapped object
  class Shelf
  {
  public:
    static inline int count = 0;

    struct Book {};

    Shelf()
    {
      count++;
      this->books_.push(new Book(), true);
    }
    Shelf(const Shelf&) = delete;
    ~Shelf() { count--; }

    std::optional<Array*> books() { return &this->books_; }

  private:
    Array books_;
  };
}

TESTCASE(PointersToRubyObjectsAreFreed)
{
  define_class<Shelf::Book>("Book");
  define_class<Shelf>("Shelf")
    .define_constructor(Constructor<Shelf>())
    .define_method("books", &Shelf::books, Return().keepAlive());

  Module m = define_module("Testing");
  Object size = m.module_eval("Shelf.new.books.size");
  ASSERT_EQUAL(1, detail::From_Ruby<int>().convert(size));

  // A few shelves can stay alive because there are still references to them on the stack
  std::string code = R"(
    500.times { Shelf.new.books; nil }
    3.times { GC.start }
  )";
  m.module_eval(code);
  ASSERT((Shelf::count < 50));
}
