#include <complex>

#include "unittest.hpp"
#include "embed_ruby.hpp"
#include <rice/rice.hpp>
#include <rice/stl.hpp>

using namespace Rice;

TESTSUITE(Vector);

namespace
{
  class MyClass;
  class SomeClass;
  class Factory;
  class MyClass2;
}

SETUP(Vector)
{
  embed_ruby();
}

TEARDOWN(Vector)
{
  Rice::detail::Registries::instance.natives.reset(rb_mKernel);
  Data_Type<MyClass>::unbind();
  Data_Type<SomeClass>::unbind();
  Data_Type<Factory>::unbind();
  Data_Type<MyClass2>::unbind();
  rb_gc_start();
}

namespace
{
  class MyClass
  {
  public:
    std::vector<std::string> stringVector()
    {
      std::vector<std::string> result{ "One", "Two", "Three" };
      return result;
    }
  };

  class VectorRValueSink
  {
  public:
    explicit VectorRValueSink(std::vector<int>&& values)
      : values_(std::move(values))
    {
    }

    void setValues(std::vector<int>&& values)
    {
      values_ = std::move(values);
    }

    size_t size() const
    {
      return values_.size();
    }

  private:
    std::vector<int> values_;
  };
}

Class makeVectorClass()
{
  Class c = define_class<MyClass>("MyClass").
    define_constructor(Constructor<MyClass>()).
    define_method("stringVector", &MyClass::stringVector);

  return c;
}

TESTCASE(StringVector)
{
  Module m = define_module("Testing");

  Class c = define_vector<std::string>("StringVector");

  Object vec = m.module_eval("$vector = Std::StringVector.new");
  Object result = vec.call("size");
  ASSERT_EQUAL(0, detail::From_Ruby<int32_t>().convert(result));

  m.module_eval("$vector << 'one' << 'two' << 'two' << 'three'");
  result = vec.call("size");
  ASSERT_EQUAL(4, detail::From_Ruby<int32_t>().convert(result));

  m.module_eval("$vector.append('four')");
  result = vec.call("size");
  ASSERT_EQUAL(5, detail::From_Ruby<int32_t>().convert(result));

  result = vec.call("first");
  ASSERT_EQUAL("one", detail::From_Ruby<std::string>().convert(result));

  result = vec.call("last");
  ASSERT_EQUAL("four", detail::From_Ruby<std::string>().convert(result));
}

TESTCASE(StringVectorData)
{
  Module m = define_module("Testing");
  define_vector<std::string>();

  std::string code = R"(vec = Std::Vector≺string≻.new
                        vec.push("Hello")
                        vec.push("World")
                        buffer = Rice::Buffer≺string≻.new(vec.data, vec.size())
                        [buffer[0], buffer[1]])";
  Array array = m.module_eval(code);
  ASSERT_EQUAL(2, array.size());
  ASSERT_EQUAL("Hello", detail::From_Ruby<std::string>().convert(array[0].value()).c_str());
  ASSERT_EQUAL("World", detail::From_Ruby<std::string>().convert(array[1].value()).c_str());
}

TESTCASE(VectorRvalueParameters)
{
  Module m(anonymous_module());
  define_vector<int>("IntVector");

  define_class_under<VectorRValueSink>(m, "VectorRValueSink")
    .define_constructor(Constructor<VectorRValueSink, std::vector<int>&&>(), Arg("values"))
    .define_method("set_values", &VectorRValueSink::setValues, Arg("values"))
    .define_method("size", &VectorRValueSink::size);

  Object result = m.module_eval(R"(
    sink = VectorRValueSink.new(Std::IntVector.new([1, 2, 3]))
    sink.set_values(Std::IntVector.new([4, 5]))
    sink.size
  )");

  ASSERT_EQUAL(2, detail::From_Ruby<int32_t>().convert(result));
}

TESTCASE(VectorBoolReferenceLvalueToRuby)
{
  std::vector<bool> values{ true };
  auto reference = values[0];
  const auto& ref = reference;
  using To_Ruby_T = detail::remove_cv_recursive_t<decltype((ref))>;

  VALUE result = detail::To_Ruby<To_Ruby_T>().convert(ref);
  ASSERT_EQUAL(Qtrue, result);
}

TESTCASE(Constructors)
{
  Module m = define_module("Testing");

  Class c = define_vector<int>("IntVector");

  // Default constructor
  std::string code = R"(Std::IntVector.new)";
  Object vec = m.module_eval(code);
  Object result = vec.call("size");
  ASSERT_EQUAL(0, detail::From_Ruby<int32_t>().convert(result));

  detail::From_Ruby<int> fromRuby;

  // Constructor with specific size and default construtible values
  code = R"(Std::IntVector.new(3))";
  vec = m.module_eval(code);
  result = vec.call("size");
  ASSERT_EQUAL(3, fromRuby.convert(result));
  Object element = vec.call("[]", 0);
  ASSERT_EQUAL(0, fromRuby.convert(element));
  element = vec.call("[]", 1);
  ASSERT_EQUAL(0, fromRuby.convert(element));
  element = vec.call("[]", 2);
  ASSERT_EQUAL(0, fromRuby.convert(element));

  // Constructor with specific size and value
  code = R"(Std::IntVector.new(3, 5))";
  vec = m.module_eval(code);
  result = vec.call("size");
  ASSERT_EQUAL(3, fromRuby.convert(result));
  element = vec.call("[]", 0);
  ASSERT_EQUAL(5, fromRuby.convert(element));
  element = vec.call("[]", 1);
  ASSERT_EQUAL(5, fromRuby.convert(element));
  element = vec.call("[]", 2);
  ASSERT_EQUAL(5, fromRuby.convert(element));

  // Custom constructor
  code = R"(Std::IntVector.new([1, 2, 3]))";
  vec = m.module_eval(code);
  result = vec.call("size");
  ASSERT_EQUAL(3, fromRuby.convert(result));
  element = vec.call("[]", 0);
  ASSERT_EQUAL(1, fromRuby.convert(element));
  element = vec.call("[]", 1);
  ASSERT_EQUAL(2, fromRuby.convert(element));
  element = vec.call("[]", 2);
  ASSERT_EQUAL(3, fromRuby.convert(element));
}

TESTCASE(WrongElementType)
{
  Module m = define_module("Testing");

  Class c = define_vector<std::string>("StringVector");

  Object vec = m.module_eval("$vector = Std::StringVector.new");
  ASSERT_EXCEPTION_CHECK(
    Exception,
    m.module_eval("$vector << 1"),
    ASSERT_EQUAL("wrong argument type Integer (expected String)", ex.what()));
}

TESTCASE(Empty)
{
  Module m = define_module("Testing");

  Class c = define_vector<std::int32_t>("IntVector");
  Object vec = c.call("new");

  Object result = vec.call("size");
  ASSERT_EQUAL(0, detail::From_Ruby<int32_t>().convert(result));

  result = vec.call("empty?");
  ASSERT_EQUAL(Qtrue, result.value());

  result = vec.call("first");
  ASSERT(result.is_nil());

  result = vec.call("last");
  ASSERT(result.is_nil());
}

TESTCASE(BoolVector)
{
  Class boolVecClass = define_vector<bool>("BoolVector");

  Object vec = boolVecClass.call("new");
  vec.call("resize", 3, true);

  Object result = vec.call("size");
  ASSERT_EQUAL(3, detail::From_Ruby<int32_t>().convert(result));
  result = vec.call("first");
  ASSERT_EQUAL(Qtrue, result.value());

  Object enumerable = vec.call("each");
  Object arr = enumerable.call("to_a");
  Object size = arr.call("size");
  ASSERT_EQUAL(3, detail::From_Ruby<int32_t>().convert(size));

  result = vec.call("[]", 0);
  ASSERT_EQUAL(Qtrue, result.value());

  result = vec.call("[]=", 1, false);
  result = vec.call("[]", 1);
  ASSERT_EQUAL(Qfalse, result.value());

  std::string code = R"(array = self.each.to_a
                        array == [true, false, true])";

  result = vec.instance_eval(code);
  ASSERT_EQUAL(Qtrue, result.value());

  result = vec.call("delete", 1);
  ASSERT_EQUAL(Qtrue, result.value());
  result = vec.call("size");
  ASSERT_EQUAL(2, detail::From_Ruby<int32_t>().convert(result));

  vec.call("clear");
  result = vec.call("size");
  ASSERT_EQUAL(0, detail::From_Ruby<int32_t>().convert(result));
}

TESTCASE(Indexing)
{
  Module m = define_module("Testing");

  Class c = define_vector<std::int32_t>("IntVector");
  Object vec = c.call("new");
  vec.call("push", 0);
  vec.call("push", 1);
  vec.call("push", 2);

  Object result = vec.call("size");
  ASSERT_EQUAL(3, detail::From_Ruby<int32_t>().convert(result));

  result = vec.call("[]", 0);
  ASSERT_EQUAL(0, detail::From_Ruby<int32_t>().convert(result));

  result = vec.call("[]", 1);
  ASSERT_EQUAL(1, detail::From_Ruby<int32_t>().convert(result));

  result = vec.call("[]", 2);
  ASSERT_EQUAL(2, detail::From_Ruby<int32_t>().convert(result));

  result = vec.call("[]", 3);
  ASSERT(result.is_nil());

  result = vec.call("[]", -1);
  ASSERT_EQUAL(2, detail::From_Ruby<int32_t>().convert(result));

  result = vec.call("[]", -2);
  ASSERT_EQUAL(1, detail::From_Ruby<int32_t>().convert(result));

  result = vec.call("[]", -3);
  ASSERT_EQUAL(0, detail::From_Ruby<int32_t>().convert(result));

  result = vec.call("[]", -4);
  ASSERT(result.is_nil());

  result = vec.call("[]", -7);
  ASSERT(result.is_nil());
}

TESTCASE(IndexingEmptyVector)
{
  Module m = define_module("Testing");

  Class c = define_vector<std::int32_t>("IntVector");
  Object vec = c.call("new");

  Object result = vec.call("size");
  ASSERT_EQUAL(0, detail::From_Ruby<int32_t>().convert(result));

  result = vec.call("[]", 0);
  ASSERT(result.is_nil());

  result = vec.call("[]", 1);
  ASSERT(result.is_nil());

  result = vec.call("[]", -1);
  ASSERT(result.is_nil());
}

TESTCASE(Slice)
{
  Module m = define_module("Testing");

  Class c = define_vector<std::int32_t>("IntVector");
  Object vec = c.call("new");
  vec.call("push", 7);
  vec.call("push", 8);
  vec.call("push", 9);
  vec.call("push", 10);
  vec.call("push", 11);
  vec.call("push", 12);

  Array result = vec.call("[]", 3, 1);
  std::vector<std::int32_t> slice = result.to_vector<int32_t>();
  ASSERT_EQUAL(1u, slice.size());
  ASSERT_EQUAL(10, slice[0]);

  result = vec.call("[]", 3, 2);
  slice = result.to_vector<int32_t>();
  ASSERT_EQUAL(2u, slice.size());
  ASSERT_EQUAL(10, slice[0]);
  ASSERT_EQUAL(11, slice[1]);

  result = vec.call("[]", 4, 10);
  slice = result.to_vector<int32_t>();
  ASSERT_EQUAL(2u, slice.size());
  ASSERT_EQUAL(11, slice[0]);
  ASSERT_EQUAL(12, slice[1]);

  result = vec.call("[]", -1, 2);
  slice = result.to_vector<int32_t>();
  ASSERT_EQUAL(1u, slice.size());
  ASSERT_EQUAL(12, slice[0]);
}

TESTCASE(CharPointers)
{
  Module m = define_module("Testing");
  m.define_module_function("char_pointers", []()
  {
    return std::vector<const char*>{ "one", "two", "three" };
  });

  std::string code = R"(
    vector = Testing.char_pointers
    [vector.first, vector.last, vector[1], vector.to_a, vector[1, 2], vector.map(&:upcase), vector.size]
  )";
  Array result = m.module_eval(code);
  ASSERT_EQUAL(R"(["one", "three", "two", ["one", "two", "three"], ["two", "three"], ["ONE", "TWO", "THREE"], 3])",
    result.inspect().str());
}

TESTCASE(Sizing)
{
  Module m = define_module("Testing");

  Class c = define_vector<std::int32_t>("IntVector");
  Object vec = c.call("new");
  vec.call("resize", 10);

  Object result = vec.call("size");
  ASSERT_EQUAL(10, detail::From_Ruby<int32_t>().convert(result));

  vec.call("clear");

  result = vec.call("size");
  ASSERT_EQUAL(0, detail::From_Ruby<int32_t>().convert(result));
}

TESTCASE(ToString)
{
  Module m = define_module("Testing");

  Class c = define_vector<std::int32_t>("IntVector");
  Object vec = c.call("new");
  vec.call("resize", 3);

  Object result = vec.call("to_s");
  ASSERT_EQUAL("[0, 0, 0]", detail::From_Ruby<std::string>().convert(result));

  vec.call("clear");

  result = vec.call("to_s");
  ASSERT_EQUAL("[]", detail::From_Ruby<std::string>().convert(result));
}

TESTCASE(Update)
{
  Module m = define_module("Testing");

  Class c = define_vector<std::string>("StringVector");
  Object vec = c.call("new");
  vec.call("push", "original 1");
  vec.call("push", "original 2");

  Object result = vec.call("size");
  ASSERT_EQUAL(2, detail::From_Ruby<int32_t>().convert(result));

  vec.call("[]=", 1, "new 2");

  result = vec.call("[]", 1);
  ASSERT_EQUAL("new 2", detail::From_Ruby<std::string>().convert(result));

  ASSERT_EXCEPTION_CHECK(
    Exception,
    result = vec.call("[]=", 99999, "new 2"),
    ASSERT_EQUAL("Invalid index: 99999", ex.what()));
}

TESTCASE(InsertAtEnds)
{
  Class c = define_vector<int64_t>("Int64Vector");

  // Inserting into an empty vector
  Object vec = c.call("new");
  Object result = vec.call("insert", 0, 11);
  ASSERT(result.is_equal(vec));
  ASSERT_EQUAL("[11]", detail::From_Ruby<std::string>().convert(vec.call("to_s")));

  vec = c.call("new");
  vec.call("insert", -1, 11);
  ASSERT_EQUAL("[11]", detail::From_Ruby<std::string>().convert(vec.call("to_s")));

  // Inserting after the last element
  vec.call("insert", 1, 22);
  ASSERT_EQUAL("[11, 22]", detail::From_Ruby<std::string>().convert(vec.call("to_s")));

  vec.call("insert", -1, 33);
  ASSERT_EQUAL("[11, 22, 33]", detail::From_Ruby<std::string>().convert(vec.call("to_s")));

  // Inserting before the first element
  vec.call("insert", 0, 44);
  ASSERT_EQUAL("[44, 11, 22, 33]", detail::From_Ruby<std::string>().convert(vec.call("to_s")));

  vec.call("insert", -5, 55);
  ASSERT_EQUAL("[55, 44, 11, 22, 33]", detail::From_Ruby<std::string>().convert(vec.call("to_s")));
}

TESTCASE(InsertOutOfBounds)
{
  Class c = define_vector<int64_t>("Int64Vector");
  Object vec = c.call("new");
  vec.call("push", 11);

  ASSERT_EXCEPTION_CHECK(
    Exception,
    vec.call("insert", 2, 22),
    ASSERT_EQUAL("Invalid index: 2", ex.what()));

  ASSERT_EXCEPTION_CHECK(
    Exception,
    vec.call("insert", -3, 22),
    ASSERT_EQUAL("Invalid index: -3", ex.what()));

  ASSERT_EQUAL("[11]", detail::From_Ruby<std::string>().convert(vec.call("to_s")));
}

TESTCASE(Modify)
{
  Module m = define_module("Testing");

  Class c = define_vector<int64_t>("Int64Vector");
  Object vec = c.call("new");

  Object result = vec.call("push", 11);
  ASSERT(result.is_equal(vec));

  result = vec.call("push", 22);
  ASSERT(result.is_equal(vec));

  result = vec.call("size");
  ASSERT_EQUAL(2, detail::From_Ruby<int32_t>().convert(result));

  result = vec.call("insert", 1, 33);
  ASSERT(result.is_equal(vec));

  result = vec.call("to_s");
  ASSERT_EQUAL("[11, 33, 22]", detail::From_Ruby<std::string>().convert(result));

  result = vec.call("insert", -2, 34);

  result = vec.call("size");
  ASSERT_EQUAL(4, detail::From_Ruby<int32_t>().convert(result));

  result = vec.call("to_s");
  ASSERT_EQUAL("[11, 33, 34, 22]", detail::From_Ruby<std::string>().convert(result));

  result = vec.call("delete", 11);
  ASSERT_EQUAL(11, detail::From_Ruby<int64_t>().convert(result));

  result = vec.call("size");
  ASSERT_EQUAL(3, detail::From_Ruby<int32_t>().convert(result));

  result = vec.call("delete_at", 0);
  ASSERT_EQUAL(33, detail::From_Ruby<int64_t>().convert(result));

  result = vec.call("size");
  ASSERT_EQUAL(2, detail::From_Ruby<int32_t>().convert(result));

  result = vec.call("pop");
  ASSERT_EQUAL(22, detail::From_Ruby<int64_t>().convert(result));

  result = vec.call("size");
  ASSERT_EQUAL(1, detail::From_Ruby<int32_t>().convert(result));

  result = vec.call("pop");
  ASSERT_EQUAL(34, detail::From_Ruby<int32_t>().convert(result));

  result = vec.call("size");
  ASSERT_EQUAL(0, detail::From_Ruby<int32_t>().convert(result));

  result = vec.call("pop");
  ASSERT(result.is_nil());
}

TESTCASE(DeleteAtNegativeIndex)
{
  Class c = define_vector<std::int32_t>("IntVector");
  Module m = define_module("Testing");

  std::string code = R"(vector = Std::IntVector.new([1, 2, 3, 4])
                        [vector.delete_at(-1), vector.delete_at(-3), vector.to_a])";
  Array result = m.module_eval(code);
  ASSERT_EQUAL("[4, 1, [2, 3]]", result.inspect().str());
}

TESTCASE(DeleteAtOutOfRange)
{
  Class c = define_vector<std::int32_t>("IntVector");
  Module m = define_module("Testing");

  std::string code = R"(vector = Std::IntVector.new([1, 2, 3])
                        [3, 100_000_000, -4].map { |index| vector.delete_at(index) } << vector.to_a)";
  Array result = m.module_eval(code);
  ASSERT_EQUAL("[nil, nil, nil, [1, 2, 3]]", result.inspect().str());
}

TESTCASE(DeleteAtEmpty)
{
  Class c = define_vector<std::int32_t>("IntVector");
  Module m = define_module("Testing");

  std::string code = R"(vector = Std::IntVector.new
                        [vector.delete_at(0), vector.delete_at(-1)])";
  Array result = m.module_eval(code);
  ASSERT_EQUAL("[nil, nil]", result.inspect().str());
}

TESTCASE(SliceOutOfBounds)
{
  define_vector<int>("IntVector");

  // This is the same as a Ruby array
  Module m = define_module("Testing");
  std::string code = R"(
    [Std::IntVector.new([1, 2, 3]), [1, 2, 3]].map do |values|
      [values[2, 1], values[3, 1], values[4, 1], values[-3, 1], values[-4, 1], values[0, 0], values[0, -1]]
    end
  )";
  Array result = m.module_eval(code);
  ASSERT_EQUAL("[[3], [], nil, [1], nil, [], nil]", String(result[1].call("inspect")).str());
  ASSERT_EQUAL("[[3], [], nil, [1], nil, [], nil]", String(result[0].call("inspect")).str());
}

TESTCASE(SliceNegativeLength)
{
  Class c = define_vector<std::int32_t>("IntVector");
  Module m = define_module("Testing");

  std::string code = R"(vector = Std::IntVector.new([1, 2, 3])
                        [vector[1, -5], vector[0, -1], vector[-1, -1]])";
  Array result = m.module_eval(code);
  ASSERT_EQUAL("[nil, nil, nil]", result.inspect().str());
}

TESTCASE(SliceLongLength)
{
  Class c = define_vector<std::int32_t>("IntVector");
  Module m = define_module("Testing");

  // The second length is the largest signed 64 bit value
  std::string code = R"(vector = Std::IntVector.new([1, 2, 3])
                        [vector[1, 99], vector[1, 9_223_372_036_854_775_807], vector[1, 0]])";
  Array result = m.module_eval(code);
  ASSERT_EQUAL("[[2, 3], [2, 3], []]", result.inspect().str());
}

TESTCASE(Clone)
{
  Module m = define_module("Testing");

  Class c = define_vector<double>("DoubleVector");
  Object object = c.call("new");

  object.call("push", 11.1);
  object.call("push", 22.2);
  std::vector<double>& vec = detail::From_Ruby<std::vector<double>&>().convert(object);

  Object result = object.call("clone");
  std::vector<double>& vecClone = detail::From_Ruby<std::vector<double>&>().convert(result);

  ASSERT_EQUAL(vec.size(), vecClone.size());
  ASSERT_EQUAL(vec[0], vecClone[0]);
  ASSERT_EQUAL(vec[1], vecClone[1]);

  vecClone.push_back(33.3);
  ASSERT_NOT_EQUAL(vec.size(), vecClone.size());
}


namespace
{
  class SomeClass
  {
  public:
    SomeClass(int value) : value(value)
    {
    }
    int value;
  };

  std::vector<std::unique_ptr<SomeClass>> uniqueVector()
  {
    std::vector<std::unique_ptr<SomeClass>> result;
    result.push_back(std::make_unique<SomeClass>(1));
    result.push_back(std::make_unique<SomeClass>(2));
    return result;
  }
}

TESTCASE(UniqueVector)
{
  Module m(anonymous_module());

  Class c = define_class<SomeClass>("SomeClass").
    define_constructor(Constructor<SomeClass, int>()).
    define_attr("value", &SomeClass::value);

  m.define_module_function("unique_vector", &uniqueVector);

  std::string code = R"(vector = unique_vector
                        vector.size)";

  Object result = m.module_eval(code);
  ASSERT_EQUAL(2, detail::From_Ruby<int32_t>().convert(result));
}

namespace
{
  struct Item
  {
    int value = 1;
  };
}

TESTCASE(MissingObjects)
{
  define_class<Item>("Item")
    .define_constructor(Constructor<Item>());
  define_vector<Item>("ItemVector");
  define_vector<Item*>("ItemPointerVector");

  Module m = define_module("Testing");

  std::string code = R"(vector = Std::ItemVector.new
                        [vector.first, vector.last, vector[0], vector[-1]])";
  Array result = m.module_eval(code);
  ASSERT_EQUAL("[nil, nil, nil, nil]", result.inspect().str());

  Data_Object<std::vector<Item*>> pointers(new std::vector<Item*>{ nullptr }, true);
  Object item = pointers.call("[]", 0);
  ASSERT(item.is_nil());
}

namespace
{
  class NotComparable
  {
  public:
    NotComparable(uint32_t value) : value_(value)
    {
    };

    uint32_t value_;
  };
}

TESTCASE(NotComparable)
{
  define_class<NotComparable>("NotComparable").
    define_constructor(Constructor<NotComparable, uint32_t>());

  Class c = define_vector<NotComparable>("NotComparableVector");

  Object vec = c.call("new");
  vec.call("push", NotComparable(1));
  vec.call("push", NotComparable(2));
  vec.call("push", NotComparable(3));

  Object result = vec.instance_eval("respond_to?(:delete)");
  ASSERT_EQUAL(Qfalse, result.value());

  result = vec.call("length");
  ASSERT_EQUAL(3u, detail::From_Ruby<size_t>().convert(result));

  result = vec.instance_eval("method(:include?).owner == self.class");
  ASSERT_EQUAL(Qfalse, result.value());

  result = vec.instance_eval("respond_to?(:index)");
  ASSERT_EQUAL(Qfalse, result.value());

  result = vec.instance_eval("method(:==).owner == self.class");
  ASSERT_EQUAL(Qfalse, result.value());

  result = vec.instance_eval("method(:eql?).owner == self.class");
  ASSERT_EQUAL(Qfalse, result.value());
}

TESTCASE(NotDefaultConstructable)
{
  define_class<NotComparable>("NotComparable").
    define_constructor(Constructor<NotComparable, uint32_t>());

  Class c = define_vector<NotComparable>("NotComparableVector");
  Object vec = c.call("new");

  Object result = vec.call("resize", 10);
  ASSERT(result.is_nil());

  result = vec.call("length");
  ASSERT_EQUAL(0u, detail::From_Ruby<size_t>().convert(result));
}

TESTCASE(NotPrintable)
{
  define_class<NotComparable>("NotComparable").
    define_constructor(Constructor<NotComparable, uint32_t>());

  Class c = define_vector<NotComparable>("NotComparableVector");

  Object vec = c.call("new");
  vec.call("push", NotComparable(1));
  vec.call("push", NotComparable(2));
  vec.call("push", NotComparable(3));

  Object result = vec.call("to_s");
  ASSERT_EQUAL("[Not printable]", detail::From_Ruby<std::string>().convert(result));
}

namespace
{
  class Comparable
  {
  public:
    Comparable(uint32_t value) : value_(value)
    {
    };

    bool operator==(const Comparable& other) const
    {
      return this->value_ == other.value_;
    }

    uint32_t value_;
  };

  inline std::ostream& operator<<(std::ostream& stream, Comparable const& comparable)
  {
    stream << "Comparable(" << std::to_string(comparable.value_) << ")";
    return stream;
  }
}

TESTCASE(Comparable)
{
  define_class<Comparable>("IsComparable").
    define_constructor(Constructor<Comparable, uint32_t>());

  Class c = define_vector<Comparable>("ComparableVector");

  Object vec = c.call("new");

  Comparable comparable1(1);
  vec.call("push", comparable1);

  Comparable comparable2(2);
  vec.call("push", comparable2);

  Comparable comparable3(3);
  vec.call("push", comparable3);

  Object result = vec.call("delete", Comparable(1));
  Comparable comparable = detail::From_Ruby<Comparable>().convert(result);
  ASSERT_EQUAL(1u, comparable.value_);

  result = vec.call("length");
  ASSERT_EQUAL(2u, detail::From_Ruby<size_t>().convert(result));

  result = vec.call("include?", Comparable(2));
  ASSERT_EQUAL(Qtrue, result.value());

  result = vec.call("index", Comparable(3));
  ASSERT_EQUAL(1u, detail::From_Ruby<size_t>().convert(result.value()));
}

TESTCASE(ComparableEqual)
{
  define_class<Comparable>("IsComparable").
    define_constructor(Constructor<Comparable, uint32_t>());

  Comparable comparable1a(1);
  Comparable comparable1b(1);
  Comparable comparable2(2);

  Class c = define_vector<Comparable>("ComparableVector");

  Object vec1 = c.call("new");
  Object vec2 = c.call("new");
  Object vec3 = c.call("new");

  Object result = vec1.call("eql?", vec2);
  ASSERT_EQUAL(Qtrue, result.value());

  vec1.call("push", comparable1a);
  result = vec1.call("==", vec2);
  ASSERT_EQUAL(Qfalse, result.value());

  vec2.call("push", comparable1b);
  result = vec1.call("==", vec2);
  ASSERT_EQUAL(Qtrue, result.value());

  vec3.call("push", comparable2);
  result = vec1.call("==", vec3);
  ASSERT_EQUAL(Qfalse, result.value());
}

namespace
{
  class ComparableButNotBool
  {
  public:
    ComparableButNotBool(uint32_t value) : value_(value)
    {
    };

    std::string operator==(const ComparableButNotBool&)
    {
      return "not a boolean";
    }

    uint32_t value_;
  };
}

TESTCASE(ComparableButNotBool)
{
  define_class<ComparableButNotBool>("IsComparableButNotBool").
    define_constructor(Constructor<ComparableButNotBool, uint32_t>());

  Class c = define_vector<ComparableButNotBool>("ComparableButNotBoolVector");

  Object vec = c.call("new");
  vec.call("push", ComparableButNotBool(1));
  vec.call("push", ComparableButNotBool(2));
  vec.call("push", ComparableButNotBool(3));

  Object result = vec.instance_eval("respond_to?(:delete)");
  ASSERT_EQUAL(Qfalse, result.value());

  result = vec.call("length");
  ASSERT_EQUAL(3u, detail::From_Ruby<size_t>().convert(result));

  result = vec.instance_eval("method(:include?).owner == self.class");
  ASSERT_EQUAL(Qfalse, result.value());

  result = vec.instance_eval("respond_to?(:index)");
  ASSERT_EQUAL(Qfalse, result.value());

  result = vec.instance_eval("method(:==).owner == self.class");
  ASSERT_EQUAL(Qfalse, result.value());

  result = vec.instance_eval("method(:eql?).owner == self.class");
  ASSERT_EQUAL(Qfalse, result.value());
}

namespace
{
  class ComparableButNotComparable
  {
  public:
    ComparableButNotComparable(uint32_t value) : value_(value)
    {
    };

    bool operator==(const ComparableButNotComparable& other) const
    {
      return this->value_ == other.value_;
    }

    uint32_t value_;
  };
}

namespace Rice::detail
{
  template<>
  struct is_comparable<ComparableButNotComparable> : std::false_type {};
}

TESTCASE(ComparableButNotComparable)
{
  define_class<ComparableButNotComparable>("ComparableButNotComparable").
    define_constructor(Constructor<ComparableButNotComparable, uint32_t>());

  Class c = define_vector<ComparableButNotComparable>("ComparableButNotComparableVector");

  Object vec = c.call("new");
  vec.call("push", ComparableButNotComparable(1));
  vec.call("push", ComparableButNotComparable(2));
  vec.call("push", ComparableButNotComparable(3));

  Object result = vec.instance_eval("respond_to?(:delete)");
  ASSERT_EQUAL(Qfalse, result.value());

  result = vec.call("length");
  ASSERT_EQUAL(3u, detail::From_Ruby<size_t>().convert(result));

  result = vec.instance_eval("method(:include?).owner == self.class");
  ASSERT_EQUAL(Qfalse, result.value());

  result = vec.instance_eval("respond_to?(:index)");
  ASSERT_EQUAL(Qfalse, result.value());

  result = vec.instance_eval("method(:==).owner == self.class");
  ASSERT_EQUAL(Qfalse, result.value());

  result = vec.instance_eval("method(:eql?).owner == self.class");
  ASSERT_EQUAL(Qfalse, result.value());
}

TESTCASE(DefaultConstructable)
{
  define_class<Comparable>("IsComparable").
    define_constructor(Constructor<Comparable, uint32_t>());

  Class c = define_vector<Comparable>("ComparableVector");
  Object vec = c.call("new");

  Object result = vec.call("resize", 10);
  ASSERT(result.is_nil());

  result = vec.call("length");
  ASSERT_EQUAL(0u, detail::From_Ruby<size_t>().convert(result));
}

TESTCASE(Printable)
{
  define_class<Comparable>("IsComparable").
    define_constructor(Constructor<Comparable, uint32_t>());

  Class c = define_vector<Comparable>("ComparableVector");

  Object vec = c.call("new");
  vec.call("push", Comparable(1));
  vec.call("push", Comparable(2));
  vec.call("push", Comparable(3));

  Object result = vec.call("to_s");
  ASSERT_EQUAL("[Comparable(1), Comparable(2), Comparable(3)]", detail::From_Ruby<std::string>().convert(result));
}

namespace
{
  std::vector<std::complex<double>> returnComplexVector()
  {
    std::complex<double> complex1(1, 1);
    std::complex<double> complex2(2, 2);
    std::complex<double> complex3(3, 3);

    std::vector<std::complex<double>> result;
    result.push_back(complex1);
    result.push_back(complex2);
    result.push_back(complex3);
    return result;
  }

  std::vector<std::complex<double>> passComplexVector(std::vector<std::complex<double>>& complexes)
  {
    return complexes;
  }
}

TESTCASE(AutoRegisterReturn)
{
  define_global_function("return_complex_vector", &returnComplexVector);

  Module m = define_module("Testing");
  Object vec = m.module_eval("return_complex_vector");
  ASSERT_EQUAL("Std::Vector≺complex≺double≻≻", vec.class_name().str());

  std::string code = R"(vector = return_complex_vector
                        complex = vector.last
                        complex == Complex(3, 3))";

  Object result = m.module_eval(code);
  ASSERT_EQUAL(Qtrue, result.value());

  // Now register this same vector
  define_vector<std::complex<double>>("ComplexVector");
  code = R"(vector = Std::ComplexVector.new)";
  result = m.module_eval(code);
  ASSERT(result.is_instance_of(vec.class_of()));
}

TESTCASE(AutoRegisterParameter)
{
  define_global_function("pass_complex_vector", &passComplexVector);

  std::string code = R"(vector = Std::Vector≺complex≺double≻≻.new
                        vector << Complex(4.0, 4.0)
                        vector << Complex(5.0, 5.0)
                        pass_complex_vector(vector))";

  Module m = define_module("Testing");
  Object vec = m.module_eval(code);

  Object result = vec.call("size");
  ASSERT_EQUAL("Std::Vector≺complex≺double≻≻", vec.class_name().str());
  ASSERT_EQUAL(2, detail::From_Ruby<int32_t>().convert(result));

  std::vector<std::complex<double>> complexes = detail::From_Ruby<std::vector<std::complex<double>>>().convert(vec);
  ASSERT_EQUAL(complexes[0], std::complex<double>(4, 4));
  ASSERT_EQUAL(complexes[1], std::complex<double>(5, 5));
}

TESTCASE(AutoRegisterException)
{
  std::string code = R"(
    begin
      Std::Vector≺complex≺double≻≻.new('!!!!')
    rescue => e
      name = e.class.name
      "#{e.class.name} #{e.message} #{(e.backtrace || []).join("\n")}"  # shoud not raise 'incompatible character encodings: BINARY (ASCII-8BIT) and UTF-8' ?
    end
    "reachable! - #{name}"
  )";

  Module m = define_module("Testing");
  Object result = m.module_eval(code);
  std::string actual = detail::From_Ruby<std::string>().convert(result);
  ASSERT_EQUAL("reachable! - ArgumentError", actual);
}

namespace
{
  std::vector<std::string> defaultVector(std::vector<std::string> strings = {"one", "two", "three"})
  {
    return strings;
  }
}

TESTCASE(DefaultValue)
{
  define_vector<std::string>("StringVector");
  define_global_function("default_vector", &defaultVector, Arg("strings") = std::vector<std::string> { "one", "two", "three" });

  Module m = define_module("Testing");
  Object result = m.module_eval("default_vector");
  std::vector<std::string> actual = detail::From_Ruby<std::vector<std::string>>().convert(result);

  std::vector<std::string> expected{ "one", "two", "three" };

  ASSERT_EQUAL(expected.size(), actual.size());
  ASSERT_EQUAL(expected[0], actual[0]);
  ASSERT_EQUAL(expected[1], actual[1]);
  ASSERT_EQUAL(expected[2], actual[2]);
}

TESTCASE(ToArray)
{
  Module m = define_module("Testing");

  Class c = define_vector<std::string>("StringVector").
    define_constructor(Constructor<std::vector<std::string>>());

  std::string code = R"(vector = Std::StringVector.new
                        vector << "abc"
                        vector << "def"
                        vector << "ghi"
                        vector.to_a)";

  Array array = m.module_eval(code);
  ASSERT_EQUAL(3, array.size());

  ASSERT_EQUAL("abc", detail::From_Ruby<std::string>().convert(array[0].value()));
  ASSERT_EQUAL("def", detail::From_Ruby<std::string>().convert(array[1].value()));
  ASSERT_EQUAL("ghi", detail::From_Ruby<std::string>().convert(array[2].value()));
}

namespace
{
  std::vector<int> ints;
  std::vector<float> floats;
  std::vector<std::string> strings;

  void arrayToVector(std::vector<int> aInts, std::vector<float> aFloats, std::vector<std::string> aStrings)
  {
    ints = aInts;
    floats = aFloats;
    strings = aStrings;
  }

  void arrayToVectorRefs(std::vector<int>& aInts, std::vector<float>& aFloats, std::vector<std::string>& aStrings)
  {
    ints = aInts;
    floats = aFloats;
    strings = aStrings;
  }

  void arrayToVectorPointers(std::vector<int>* aInts, std::vector<float>* aFloats, std::vector<std::string>* aStrings)
  {
    ints = *aInts;
    floats = *aFloats;
    strings = *aStrings;
  }
}

TESTCASE(ArrayToVector)
{
  define_global_function("array_to_vector", &arrayToVector);

  Module m = define_module("Testing");

  std::string code = "array_to_vector([7, 9, 1_000_000], [49.0, 78.0, 999.0], %w[one two three])";
  m.module_eval(code);

  ASSERT_EQUAL(3u, ints.size());
  ASSERT_EQUAL(7, ints[0]);
  ASSERT_EQUAL(9, ints[1]);
  ASSERT_EQUAL(1'000'000, ints[2]);

  ASSERT_EQUAL(3u, floats.size());
  ASSERT_EQUAL(49.0, floats[0]);
  ASSERT_EQUAL(78.0, floats[1]);
  ASSERT_EQUAL(999.0, floats[2]);

  ASSERT_EQUAL(3u, strings.size());
  ASSERT_EQUAL("one", strings[0]);
  ASSERT_EQUAL("two", strings[1]);
  ASSERT_EQUAL("three", strings[2]);
}

TESTCASE(ArrayToVectorRefs)
{
  define_global_function("array_to_vector_refs", &arrayToVectorRefs);

  Module m = define_module("Testing");

  std::string code = "array_to_vector_refs([8, 10, 1_000_001], [50.0, 79.0, 1_000.0], %w[eleven twelve thirteen])";
  m.module_eval(code);

  ASSERT_EQUAL(3u, ints.size());
  ASSERT_EQUAL(8, ints[0]);
  ASSERT_EQUAL(10, ints[1]);
  ASSERT_EQUAL(1'000'001, ints[2]);

  ASSERT_EQUAL(3u, floats.size());
  ASSERT_EQUAL(50.0, floats[0]);
  ASSERT_EQUAL(79.0, floats[1]);
  ASSERT_EQUAL(1'000.0, floats[2]);

  ASSERT_EQUAL(3u, strings.size());
  ASSERT_EQUAL("eleven", strings[0]);
  ASSERT_EQUAL("twelve", strings[1]);
  ASSERT_EQUAL("thirteen", strings[2]);
}

TESTCASE(ArrayToVectorPointers)
{
  define_global_function("array_to_vector_pointers", &arrayToVectorPointers);

  Module m = define_module("Testing");

  std::string code = "array_to_vector_pointers([9, 11, 1_000_002], [51.0, 80.0, 1_001.0], %w[fourteen fifteen sixteen])";
  m.module_eval(code);

  ASSERT_EQUAL(3u, ints.size());
  ASSERT_EQUAL(9, ints[0]);
  ASSERT_EQUAL(11, ints[1]);
  ASSERT_EQUAL(1'000'002, ints[2]);

  ASSERT_EQUAL(3u, floats.size());
  ASSERT_EQUAL(51.0, floats[0]);
  ASSERT_EQUAL(80.0, floats[1]);
  ASSERT_EQUAL(1'001.0, floats[2]);

  ASSERT_EQUAL(3u, strings.size());
  ASSERT_EQUAL("fourteen", strings[0]);
  ASSERT_EQUAL("fifteen", strings[1]);
  ASSERT_EQUAL("sixteen", strings[2]);
}

TESTCASE(ArrayToVectorWrongTypes)
{
  define_global_function("array_to_vector", &arrayToVector);

  Module m = define_module("Testing");

  std::string code = "array_to_vector([7, 9, 1_000_000], [49.0, 78.0, 999.0], [50.0, 79.0, 1000.0])";

  ASSERT_EXCEPTION_CHECK(
    Exception,
    m.module_eval(code),
    ASSERT_EQUAL("wrong argument type Float (expected String)", ex.what())
  );
}

TESTCASE(ArrayToVectorMixedTypes)
{
  define_global_function("array_to_vector", &arrayToVector);

  Module m = define_module("Testing");

  std::string code = "array_to_vector([7, 'nine', true], [49.0, 78.0, 999.0], %w[one two three])";

  ASSERT_EXCEPTION_CHECK(
    Exception,
    m.module_eval(code),
    ASSERT_EQUAL("no implicit conversion of String into Integer", ex.what())
  );
}

namespace
{
  class Factory
  {
  public:
    std::vector<std::string>* returnPointer()
    {
      return &this->instance_;
    }

    std::vector<std::string>& returnReference()
    {
      return this->instance_;
    }

    std::vector<std::string> returnValue()
    {
      return this->instance_;
    }

  public:
    static inline std::vector<std::string> instance_{ "one", "two", "three" };
  };
  
  void createFactoryClass()
  {
    define_class<Factory>("Factory").
      define_constructor(Constructor<Factory>()).
      define_method("pointer", &Factory::returnPointer).
      define_method("reference", &Factory::returnReference).
      define_method("value", &Factory::returnValue);
  }
}

TESTCASE(Returns)
{
  createFactoryClass();
  Module m = define_module("TestingModule");
  Object factory = m.module_eval("Factory.new");

  std::vector<std::string> expected{ "one", "two", "three" };

  Data_Object<std::vector<std::string>> vec1 = factory.call("pointer");
  ASSERT_EQUAL(expected, *vec1);

  Data_Object<std::vector<std::string>> vec2 = factory.call("reference");
  ASSERT_EQUAL(expected, *vec2);

  Data_Object<std::vector<std::string>> vec3 = factory.call("value");
  ASSERT_EQUAL(expected, *vec3);
}

TESTCASE(Iterate)
{
  Module m = define_module("Testing");
  Class c = define_vector<double>("DoubleVector");

  std::string code = R"(vector = Std::DoubleVector.new
                        vector << 5.0 << 6.0 << 7.0
                        updated = vector.map do |value|
                                    value * 2.0
                                  end)";

  Array result = m.module_eval(code);
  ASSERT_EQUAL(3, result.size());
  ASSERT_EQUAL(10.0, detail::From_Ruby<double>().convert(result[0].value()));
  ASSERT_EQUAL(12.0, detail::From_Ruby<double>().convert(result[1].value()));
  ASSERT_EQUAL(14.0, detail::From_Ruby<double>().convert(result[2].value()));
}

TESTCASE(ToEnumPointer)
{
  createFactoryClass();
  Module m = define_module("TestingModule");

  std::string code = R"(factory = Factory.new
                        vector = factory.pointer
                        updated = vector.each.map do |value|
                                    value + "_updated"
                                  end)";

  Array result = m.module_eval(code);

  ASSERT_EQUAL(3, result.size());
  ASSERT_EQUAL("one_updated", detail::From_Ruby<std::string>().convert(result[0].value()));
  ASSERT_EQUAL("two_updated", detail::From_Ruby<std::string>().convert(result[1].value()));
  ASSERT_EQUAL("three_updated", detail::From_Ruby<std::string>().convert(result[2].value()));
}

TESTCASE(ToEnumReference)
{
  createFactoryClass();
  Module m = define_module("TestingModule");

  std::string code = R"(factory = Factory.new
                        vector = factory.reference
                        updated = vector.each.map do |value|
                                    value + "_updated"
                                  end)";

  Array result = m.module_eval(code);

  ASSERT_EQUAL(3, result.size());
  ASSERT_EQUAL("one_updated", detail::From_Ruby<std::string>().convert(result[0].value()));
  ASSERT_EQUAL("two_updated", detail::From_Ruby<std::string>().convert(result[1].value()));
  ASSERT_EQUAL("three_updated", detail::From_Ruby<std::string>().convert(result[2].value()));
}

TESTCASE(ToEnumValue)
{
  createFactoryClass();
  Module m = define_module("TestingModule");

  std::string code = R"(factory = Factory.new
                        vector = factory.value
                        updated = vector.each.map do |value|
                                    value + "_updated"
                                  end)";

  Array result = m.module_eval(code);

  ASSERT_EQUAL(3, result.size());
  ASSERT_EQUAL("one_updated", detail::From_Ruby<std::string>().convert(result[0].value()));
  ASSERT_EQUAL("two_updated", detail::From_Ruby<std::string>().convert(result[1].value()));
  ASSERT_EQUAL("three_updated", detail::From_Ruby<std::string>().convert(result[2].value()));
}

TESTCASE(ToEnumSize)
{
  createFactoryClass();
  Module m = define_module("TestingModule");
  Object factory = m.module_eval("Factory.new");
  Object vector = factory.call("pointer");
  Object enumerable = vector.call("each");
  Object result = enumerable.call("size");

  ASSERT_EQUAL(3, detail::From_Ruby<int>().convert(result));
}

namespace
{
  std::vector<std::string*> vectorOfStringPointers()
  {
    std::vector<std::string*> result;
    std::string* pString1 = new std::string("Hello");
    result.push_back(pString1);

    std::string* pString2 = new std::string("World");
    result.push_back(pString2);

    return result;
  }
}

TESTCASE(StringPointerVector)
{
  define_global_function("vector_of_string_pointers", &vectorOfStringPointers);

  Module m(rb_mKernel);
  Data_Object<std::vector<std::string*>> vec = m.call("vector_of_string_pointers");
  ASSERT_EQUAL(2u, vec->size());

  std::string expected("Hello");
  std::string* actual = (*vec)[0];
  ASSERT_EQUAL(expected, *actual);

  std::string code = R"(vec = vector_of_string_pointers
                        outer_buffer = vec.data.buffer
                        inner_buffer = Rice::Buffer≺string≻.new(outer_buffer[1])
                        inner_buffer.to_ary(1))";
  Array array = m.module_eval(code);
  ASSERT_EQUAL(1, array.size());
  ASSERT_EQUAL("World", detail::From_Ruby<std::string>().convert(array[0].value()).c_str());
}

namespace
{
  class MyClass2
  {
  public:
    MyClass2(std::string name): name(name)
    {
    }
    std::string name;
  };

  std::vector<MyClass2*> vectorOfMyClass2Pointers()
  {
    std::vector<MyClass2*> result;
    MyClass2* pMyClass = new MyClass2("Hello MyClass2");
    result.push_back(pMyClass);
    return result;
  }
}

TESTCASE(MyClass2PointerVector)
{
  Class c = define_class<MyClass2>("MyClass2").
    define_constructor(Constructor<MyClass2, std::string>()).
    define_attr("name", &MyClass2::name, AttrAccess::Read);

  define_global_function("vector_of_myclass2_pointers", &vectorOfMyClass2Pointers);

  Module m(rb_mKernel);
  Data_Object<std::vector<MyClass2*>> result = m.call("vector_of_myclass2_pointers");
  ASSERT_EQUAL(1u, result->size());

 MyClass2* pMyClass = (*result)[0];
 ASSERT_EQUAL("Hello MyClass2", pMyClass->name);
}

TESTCASE(KeepAliveArrayConstructor)
{
  Class c = define_class<MyClass2>("MyClass2").
    define_constructor(Constructor<MyClass2, std::string>()).
    define_attr("name", &MyClass2::name, AttrAccess::Read);

  define_vector<MyClass2*>("MyClass2PointerVector");

  Module m = define_module("Testing");

  std::string code = R"(
    array = []
    3.times do |i|
      array << MyClass2.new("instance#{i + 1}")
    end

    vector = Std::MyClass2PointerVector.new(array)
    array = nil
    GC.start

    names = []
    vector.each do |instance|
      names << instance.name
    end
    names
  )";

  Array result = m.module_eval(code);
  ASSERT_EQUAL(3, result.size());
  ASSERT_EQUAL("instance1", detail::From_Ruby<std::string>().convert(result[0].value()));
  ASSERT_EQUAL("instance2", detail::From_Ruby<std::string>().convert(result[1].value()));
  ASSERT_EQUAL("instance3", detail::From_Ruby<std::string>().convert(result[2].value()));
}

TESTCASE(KeepAlive)
{
  Class c = define_class<MyClass2>("MyClass2").
    define_constructor(Constructor<MyClass2, std::string>()).
    define_attr("name", &MyClass2::name, AttrAccess::Read);

  define_vector<MyClass2*>("MyClass2PointerVector");

  Module m = define_module("Testing");

  std::string code = R"(
    vector = Std::MyClass2PointerVector.new

    # Test push_back
    3.times do |i|
      vector.push(MyClass2.new("instance#{i + 1}"))
    end

    # Test insert
    vector.insert(1, MyClass2.new("inserted"))

    # Test []=
    vector[0] = MyClass2.new("replaced")

    GC.start

    names = []
    vector.each do |instance|
      names << instance.name
    end
    names
  )";

  Array result = m.module_eval(code);
  ASSERT_EQUAL(4, result.size());
  ASSERT_EQUAL("replaced", detail::From_Ruby<std::string>().convert(result[0].value()));
  ASSERT_EQUAL("inserted", detail::From_Ruby<std::string>().convert(result[1].value()));
  ASSERT_EQUAL("instance2", detail::From_Ruby<std::string>().convert(result[2].value()));
  ASSERT_EQUAL("instance3", detail::From_Ruby<std::string>().convert(result[3].value()));
}

TESTCASE(KeepAliveArgConstructors)
{
  Class c = define_class<MyClass2>("MyClass2").
    define_constructor(Constructor<MyClass2, std::string>()).
    define_attr("name", &MyClass2::name, AttrAccess::Read);

  define_vector<MyClass2*>("MyClass2PointerVector");

  Module m = define_module("Testing");

  // Test copy constructor keepAlive (copy constructor is registered as initialize_copy for dup/clone)
  std::string code = R"(
    vector1 = Std::MyClass2PointerVector.new
    3.times do |i|
      vector1.push(MyClass2.new("instance#{i + 1}"))
    end

    vector2 = vector1.dup
    vector1 = nil
    GC.start

    names = []
    vector2.each do |instance|
      names << instance.name
    end
    names
  )";

  Array result = m.module_eval(code);
  ASSERT_EQUAL(3, result.size());
  ASSERT_EQUAL("instance1", detail::From_Ruby<std::string>().convert(result[0].value()));
  ASSERT_EQUAL("instance2", detail::From_Ruby<std::string>().convert(result[1].value()));
  ASSERT_EQUAL("instance3", detail::From_Ruby<std::string>().convert(result[2].value()));

  // Test fill constructor keepAlive
  code = R"(
    instance = MyClass2.new("filled")
    vector = Std::MyClass2PointerVector.new(3, instance)
    instance = nil
    GC.start

    names = []
    vector.each do |item|
      names << item.name
    end
    names
  )";

  result = m.module_eval(code);
  ASSERT_EQUAL(3, result.size());
  ASSERT_EQUAL("filled", detail::From_Ruby<std::string>().convert(result[0].value()));
  ASSERT_EQUAL("filled", detail::From_Ruby<std::string>().convert(result[1].value()));
  ASSERT_EQUAL("filled", detail::From_Ruby<std::string>().convert(result[2].value()));
}

TESTCASE(KeepAliveReturn)
{
  Class c = define_class<MyClass2>("MyClass2").
    define_constructor(Constructor<MyClass2, std::string>()).
    define_attr("name", &MyClass2::name, AttrAccess::ReadWrite);

  define_vector<MyClass2>("MyClass2Vector");

  Module m = define_module("Testing");

  // Use a method to ensure vector goes out of scope
  std::string code = R"(
    def self.get_first
      vector = Std::MyClass2Vector.new
      vector.push(MyClass2.new("first_value"))
      vector.push(MyClass2.new("last_value"))
      vector.first
    end

    def self.get_last
      vector = Std::MyClass2Vector.new
      vector.push(MyClass2.new("first_value"))
      vector.push(MyClass2.new("last_value"))
      vector.last
    end

    def self.get_index
      vector = Std::MyClass2Vector.new
      vector.push(MyClass2.new("first_value"))
      vector.push(MyClass2.new("middle_value"))
      vector.push(MyClass2.new("last_value"))
      vector[1]
    end

    item1 = self.get_first
    item2 = self.get_last
    item3 = self.get_index
    GC.start

    [item1.name, item2.name, item3.name]
  )";

  Array result = m.module_eval(code);
  ASSERT_EQUAL(3, result.size());
  ASSERT_EQUAL("first_value", detail::From_Ruby<std::string>().convert(result[0].value()));
  ASSERT_EQUAL("last_value", detail::From_Ruby<std::string>().convert(result[1].value()));
  ASSERT_EQUAL("middle_value", detail::From_Ruby<std::string>().convert(result[2].value()));
}

namespace
{
  bool typeCheckValue(std::vector<std::string>)
  {
    return true;
  }

  bool typeCheckRef(std::vector<std::string>&)
  {
    return true;
  }

  bool typeCheckPtr(std::vector<std::string>*)
  {
    return true;
  }
}

TESTCASE(TypeCheck)
{
  define_vector<int>("Vector≺int≻");
  define_vector<std::string>("Vector≺string≻");

  Module m(anonymous_module());
  m.define_module_function("check_value", &typeCheckValue).
    define_module_function("check_ref", &typeCheckRef).
    define_module_function("check_ptr", &typeCheckPtr);

  std::string code = R"(vec = Std::Vector≺string≻.new
                        check_value(vec))";
  Object result = m.module_eval(code);
  ASSERT_EQUAL(Qtrue, result.value());

  code = R"(vec = Std::Vector≺string≻.new
            check_ref(vec))";
  result = m.module_eval(code);
  ASSERT_EQUAL(Qtrue, result.value());

  code = R"(vec = Std::Vector≺string≻.new
            check_ptr(vec))";
  result = m.module_eval(code);
  ASSERT_EQUAL(Qtrue, result.value());

  code = R"(vec = Std::Vector≺int≻.new
            check_value(vec))";

  ASSERT_EXCEPTION_CHECK(
    Exception,
    result = m.module_eval(code),
    ASSERT_EQUAL("wrong argument type Std::Vector≺int≻ (expected Std::Vector≺string≻)", ex.what()));

  code = R"(vec = Std::Vector≺int≻.new
            check_ref(vec))";

  ASSERT_EXCEPTION_CHECK(
    Exception,
    result = m.module_eval(code),
    ASSERT_EQUAL("wrong argument type Std::Vector≺int≻ (expected Std::Vector≺string≻)", ex.what()));

  code = R"(vec = Std::Vector≺int≻.new
            check_ptr(vec))";

  ASSERT_EXCEPTION_CHECK(
    Exception,
    result = m.module_eval(code),
    ASSERT_EQUAL("wrong argument type Std::Vector≺int≻ (expected Std::Vector≺string≻)", ex.what()));
}

namespace
{
  class ClassA
  {
  public:
    ClassA() = default;
  };

  class ClassB
  {
  public:
    ClassB() = default;
  };

  std::string vectorOverload(std::vector<ClassA>&)
  {
    return "ClassA";
  }

  std::string vectorOverload(std::vector<ClassB>&)
  {
    return "ClassB";
  }
}

TESTCASE(VectorOverloadResolution)
{
  define_class<ClassA>("ClassA").
    define_constructor(Constructor<ClassA>());

  define_class<ClassB>("ClassB").
    define_constructor(Constructor<ClassB>());

  define_global_function<std::string(*)(std::vector<ClassA>&)>("vector_overload", &vectorOverload);
  define_global_function<std::string(*)(std::vector<ClassB>&)>("vector_overload", &vectorOverload);

  Module m = define_module("Testing");

  // When passing array with ClassA instance, should call ClassA overload
  std::string code = R"(
    a = ClassA.new
    vector_overload([a])
  )";

  Object result = m.module_eval(code);
  ASSERT_EQUAL("ClassA", detail::From_Ruby<std::string>().convert(result));

  // When passing array with ClassB instance, should call ClassB overload
  code = R"(
    b = ClassB.new
    vector_overload([b])
  )";

  result = m.module_eval(code);
  ASSERT_EQUAL("ClassB", detail::From_Ruby<std::string>().convert(result));
}

TESTCASE(Count)
{
  define_vector<int>("IntVector");
  Module m = define_module("CountTest");

  std::string code = R"(vector = Std::IntVector.new([1, 2, 3, 3])
                        [vector.count, vector.count(3), vector.count(9)])";
  Array result = m.module_eval(code);
  ASSERT_EQUAL("[4, 2, 0]", result.inspect().str());
}

namespace
{
  // Each test uses its own type so that it only counts its own objects
  template<int N>
  struct Counted
  {
    static inline int count = 0;

    Counted()
    {
      count++;
    }

    Counted(const Counted&)
    {
      count++;
    }

    ~Counted()
    {
      count--;
    }
  };

  template<int N>
  struct CountedContainer
  {
    typename std::vector<Counted<N>>::iterator begin()
    {
      return this->items.begin();
    }

    typename std::vector<Counted<N>>::iterator end()
    {
      return this->items.end();
    }

    std::vector<Counted<N>> items = std::vector<Counted<N>>(3);
  };

  // Evaluates an expression that returns 3 elements of a new container 100 times. Holding on to the elements
  // should stop the containers, and thus the elements, from being garbage collected.
  Array collectElements(std::string expression)
  {
    Module m = define_module("Testing");
    std::string code = R"(
      elements = 100.times.flat_map { )" + expression + R"( }
      GC.start
      elements
    )";
    return m.module_eval(code);
  }
}

namespace
{
  // Does not define operator==, so its vectors only have a count method that takes no arguments
  struct Ticket
  {
    Ticket(int price) : price(price) {}
    int price;
  };
}

TESTCASE(CountBlock)
{
  define_class<Ticket>("Ticket")
    .define_constructor(Constructor<Ticket, int>(), Arg("price"))
    .define_attr("price", &Ticket::price);
  define_vector<Ticket>("TicketVector");
  define_vector<int>("IntVector");

  Module m = define_module("Testing");
  std::string code = R"(
    numbers = Std::IntVector.new([1, 2, 3])
    tickets = Std::TicketVector.new([Ticket.new(5), Ticket.new(10), Ticket.new(20)])
    [numbers.count { |number| number > 1 }, tickets.count { |ticket| ticket.price > 5 }, tickets.count]
  )";
  Array result = m.module_eval(code);
  ASSERT_EQUAL("[2, 2, 3]", result.inspect().str());
}

TESTCASE(KeepAliveIterator)
{
  define_class<Counted<0>>("Counted0");
  define_class<CountedContainer<0>>("CountedContainer")
    .define_constructor(Constructor<CountedContainer<0>>())
    .define_iterator(&CountedContainer<0>::begin, &CountedContainer<0>::end);

  Array elements = collectElements("CountedContainer.new.each.map { |element| element }");
  ASSERT_EQUAL(300, elements.size());
  ASSERT_EQUAL(300, Counted<0>::count);
}

TESTCASE(KeepAliveVectorEach)
{
  define_class<Counted<1>>("Counted1");
  define_module("Testing").define_module_function("counted_vector", []() { return std::vector<Counted<1>>(3); });

  Array elements = collectElements("Testing.counted_vector.map { |element| element }");
  ASSERT_EQUAL(300, elements.size());
  ASSERT_EQUAL(300, Counted<1>::count);
}

TESTCASE(KeepAliveVectorToArray)
{
  define_class<Counted<2>>("Counted2");
  define_module("Testing").define_module_function("counted_array", []() { return std::vector<Counted<2>>(3); });

  Array elements = collectElements("Testing.counted_array.to_a");
  ASSERT_EQUAL(300, elements.size());
  ASSERT_EQUAL(300, Counted<2>::count);
}

namespace
{
  template<typename Map_T>
  Map_T createMap()
  {
    Map_T map;
    for (int i = 0; i < 3; i++)
    {
      map.emplace(i, typename Map_T::mapped_type());
    }
    return map;
  }
}

TESTCASE(KeepAliveMapToHash)
{
  define_class<Counted<3>>("Counted3");
  define_module("Testing").define_module_function("counted_map", &createMap<std::map<int, Counted<3>>>);

  Array elements = collectElements("Testing.counted_map.to_h.values");
  ASSERT_EQUAL(300, elements.size());
  ASSERT_EQUAL(300, Counted<3>::count);
}

TESTCASE(KeepAliveUnorderedMapToHash)
{
  define_class<Counted<4>>("Counted4");
  define_module("Testing").define_module_function("counted_unordered_map", &createMap<std::unordered_map<int, Counted<4>>>);

  Array elements = collectElements("Testing.counted_unordered_map.to_h.values");
  ASSERT_EQUAL(300, elements.size());
  ASSERT_EQUAL(300, Counted<4>::count);
}

TESTCASE(IterateOptional)
{
  define_module("Testing").define_module_function("optional_vector", []()
  {
    return std::vector<std::optional<int>>{ 1, std::nullopt };
  });

  // Elements that are converted to Ruby objects do not refer to the container
  Module m = define_module("Testing");
  Array elements = m.module_eval("Testing.optional_vector.map { |element| element }");
  ASSERT_EQUAL("[1, nil]", elements.inspect().str());
}

namespace
{
  // Get elements using each of the methods that access a single element
  std::string accessElements(std::string function)
  {
    Module m = define_module("Testing");
    std::string code = R"(
      vector = Testing.)" + function + R"(
      [vector.first, vector[1], vector.last]
    )";
    Object result = m.module_eval(code);
    return result.inspect().str();
  }
}

TESTCASE(AccessConvertedElements)
{
  Module m = define_module("Testing");
  m.define_module_function("optionals", []() { return std::vector<std::optional<bool>>{ true, std::nullopt, false }; });
  m.define_module_function("variants", []() { return std::vector<std::variant<int, std::string>>{ 1, std::string("two"), 3 }; });
  m.define_module_function("string_views", []() { return std::vector<std::string_view>{ "one", "two", "three" }; });
  m.define_module_function("objects", []() { return std::vector<Object>{ String("one"), Symbol("two"), String("three") }; });

  ASSERT_EQUAL("[true, nil, false]", accessElements("optionals"));
  ASSERT_EQUAL("[1, \"two\", 3]", accessElements("variants"));
  ASSERT_EQUAL("[\"one\", \"two\", \"three\"]", accessElements("string_views"));
  ASSERT_EQUAL("[\"one\", :two, \"three\"]", accessElements("objects"));
}

TESTCASE(RubyObjectsAreFreed)
{
  define_class<Counted<5>>("Counted5")
    .define_constructor(Constructor<Counted<5>>());

  Module m = define_module("Testing");
  m.define_module_function("object_vector", []()
  {
    return std::vector<Object>{ Class(rb_const_get(rb_cObject, rb_intern("Counted5"))).create() };
  });
  m.define_module_function("object_map", []()
  {
    return std::map<int, Object>{ { 1, Class(rb_const_get(rb_cObject, rb_intern("Counted5"))).create() } };
  });

  m.define_module_function("object_unordered_map", []()
  {
    return std::unordered_map<int, Object>{ { 1, Class(rb_const_get(rb_cObject, rb_intern("Counted5"))).create() } };
  });
  m.define_module_function("object_multimap", []()
  {
    return std::multimap<int, Object>{ { 1, Class(rb_const_get(rb_cObject, rb_intern("Counted5"))).create() } };
  });

  for (std::string access : { "object_vector.first", "object_vector.last", "object_vector[0]",
                              "object_vector.each { |object| object }", "object_vector.to_a", "object_vector[0, 1]", "object_vector.pop",
                              "object_map.to_h", "object_map[1]", "object_map.values[0]", "object_map.delete(1)",
                              "object_unordered_map[1]", "object_multimap[1]" })
  {
    // The first garbage collection frees the containers and the next one frees their objects. A few
    // objects can stay alive because there are still references to them on the stack.
    std::string code = R"(
      500.times { Testing.)" + access + R"(; nil }
      3.times { GC.start }
    )";
    m.module_eval(code);
    ASSERT((Counted<5>::count < 50));
  }
}

namespace
{
  struct Settings
  {
    int volume = 5;
  };

  class Playlist : public Counted<6>
  {
  public:
    using value_type = Object;
    Settings& settings() { return settings_; }
    Object settingsObject() { return Data_Object<Settings>(&settings_, false); }

  private:
    Settings settings_;
  };
}

TESTCASE(KeepAliveContainerOfRubyObjects)
{
  define_class<Settings>("Settings");
  define_class<Playlist>("Playlist")
    .define_constructor(Constructor<Playlist>())
    .define_method("settings", &Playlist::settings, Return().keepAlive())
    .define_method("settings_object", &Playlist::settingsObject, Return().keepAlive());

  Module m = define_module("Testing");
  std::string code = R"(
    settings = 100.times.map { [Playlist.new.settings, Playlist.new.settings_object] }
    3.times { GC.start }
    settings
  )";
  Object settings = m.module_eval(code);
  ASSERT((Playlist::count == 200));
}

namespace
{
  // Stores an array that contains a wrapped object
  class Album : public Counted<7>
  {
  public:
    Album()
    {
      this->array_.push(new Settings(), true);
      this->arrays_[1] = &this->array_;
    }

    Album(const Album&) = delete;

    Array* pointer() { return &this->array_; }
    const Array* constPointer() { return &this->array_; }
    std::map<int, Array*>& arrays() { return this->arrays_; }

    Array* attribute = &this->array_;

  private:
    Array array_;
    std::map<int, Array*> arrays_;
  };
}

TESTCASE(PointersToRubyObjectsAreFreed)
{
  define_class<Settings>("Settings");
  define_class<Album>("Album")
    .define_constructor(Constructor<Album>())
    .define_method("pointer", &Album::pointer, Return().keepAlive())
    .define_method("const_pointer", &Album::constPointer, Return().keepAlive())
    .define_method("arrays", &Album::arrays, Return().keepAlive())
    .define_attr("attribute", &Album::attribute, Rice::AttrAccess::Read, Return().keepAlive());

  Module m = define_module("Testing");
  for (std::string access : { "pointer", "const_pointer", "attribute", "arrays[1]" })
  {
    Object size = m.module_eval("Album.new." + access + ".size");
    ASSERT_EQUAL(1, detail::From_Ruby<int>().convert(size));

    // A few albums can stay alive because there are still references to them on the stack
    std::string code = R"(
      500.times { Album.new.)" + access + R"(; nil }
      3.times { GC.start }
    )";
    m.module_eval(code);
    ASSERT((Album::count < 50));
  }
}

TESTCASE(DataKeepsVectorAlive)
{
  define_vector<double>("DoubleVector");

  Module m = define_module("Testing");
  std::string code = R"(
    3.times { GC.start }
    before = ObjectSpace.each_object(Std::DoubleVector).count
    pointers = 100.times.map { Std::DoubleVector.new(3, 1.5).data }
    3.times { GC.start }
    ObjectSpace.each_object(Std::DoubleVector).count - before
  )";
  Object alive = m.module_eval(code);

  // A few vectors from before the test can be freed during the test
  ASSERT((detail::From_Ruby<int>().convert(alive) >= 90));
}

namespace
{
  class Person
  {
  public:
    Person(std::string name) : name_(name)
    {
    }

    std::string name() { return this->name_; }

  private:
    std::string name_;
  };
}

TESTCASE(AddedElementsAreCopied)
{
  define_class<Person>("Person")
    .define_constructor(Constructor<Person, std::string>(), Arg("name"))
    .define_method("name", &Person::name);
  define_vector<Person>("PersonVector");

  Module m = define_module("Testing");
  std::string code = R"(
    bob = Person.new("Bob")
    ann = Person.new("Ann")
    joe = Person.new("Joe")
    people = Std::PersonVector.new
    people << bob
    people.insert(0, ann)
    people[0] = joe
    [bob, ann, joe, people[0], people[1]].map(&:name).join(" ")
  )";
  String result = m.module_eval(code);
  ASSERT_EQUAL("Bob Ann Joe Joe Bob", result.c_str());
}

TESTCASE(PopEmptyVector)
{
  define_class<Person>("Person");
  define_vector<std::unique_ptr<Person>>("UniquePersonVector");
  define_vector<int>("IntVector");

  Module m = define_module("Testing");
  std::string code = R"(
    [Std::UniquePersonVector.new, Std::IntVector.new].map { |vector| [vector.pop, vector.size] }
  )";
  Array result = m.module_eval(code);
  ASSERT_EQUAL("[[nil, 0], [nil, 0]]", result.inspect().c_str());
}

TESTCASE(NilPointer)
{
  Module m = define_module("TestingNilVector");
  m.define_module_function("size", [](std::vector<int>* collection) -> int
  {
    return collection ? (int)collection->size() : -1;
  });

  Array result = m.module_eval(R"([size(nil), size([1, 2])])");
  ASSERT_EQUAL("[-1, 2]", result.inspect().c_str());
}
