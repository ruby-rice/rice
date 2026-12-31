#include <utility>

#include "unittest.hpp"
#include "embed_ruby.hpp"
#include <rice/rice.hpp>
#include <rice/stl.hpp>

using namespace Rice;

TESTSUITE(Pair);

namespace
{
  class SomeClass;
}

SETUP(Pair)
{
  embed_ruby();
}

TEARDOWN(Pair)
{
  Data_Type<SomeClass>::unbind();
  rb_gc_start();
}

TESTCASE(CreatePair)
{
  Module m = define_module("Testing");

  Class c = define_pair<int32_t, std::optional<std::string>>("IntStringPair");

  Object pair = c.call("new", 0, nullptr);

  Object result = pair.call("first");
  ASSERT_EQUAL(0, detail::From_Ruby<int32_t>().convert(result));

  result = pair.call("second");
  ASSERT(result.is_nil());

  result = pair.call("first=", 77);
  ASSERT_EQUAL(77, detail::From_Ruby<int32_t>().convert(result));

  result = pair.call("first");
  ASSERT_EQUAL(77, detail::From_Ruby<int32_t>().convert(result));

  result = pair.call("second=", "A second value");
  ASSERT_EQUAL("A second value", detail::From_Ruby<std::string>().convert(result));

  result = pair.call("second");
  ASSERT_EQUAL("A second value", detail::From_Ruby<std::string>().convert(result));
}

TESTCASE(CreatePairConst)
{
  Module m = define_module("Testing");

  Class c = define_pair<const std::string, const std::string>("ConstStringPair");
  Object pair = c.call("new", "pair1", "pair2");

  Object result = pair.call("first");
  ASSERT_EQUAL("pair1", detail::From_Ruby<std::string>().convert(result));

  result = pair.call("second");
  ASSERT_EQUAL("pair2", detail::From_Ruby<std::string>().convert(result));

#ifdef _MSC_VER
  ASSERT_EXCEPTION_CHECK(
    Exception,
    pair.call("first=", "A second value"),
    ASSERT_EQUAL("undefined method 'first=' for an instance of Std::ConstStringPair", ex.what())
  );

  ASSERT_EXCEPTION_CHECK(
    Exception,
    pair.call("second=", "A second value"),
    ASSERT_EQUAL("undefined method 'second=' for an instance of Std::ConstStringPair", ex.what())
  );
#endif
}

namespace
{
  class SomeClass
  {
  public:
    std::pair<std::string, double> pair()
    {
      return pair_;
    }

    std::pair<std::string, double> setPair(std::pair<std::string, double> value)
    {
      pair_ = value;
      return pair_;
    }

    std::pair<std::string, double> pair_{ "first value", 2.0 };
  };
}

// This test passes everywhere except for Ruby 2.7 on Windows
// and I don't know why. Throws a "bad any_cast" from MethodData::data
TESTCASE(AutoRegister)
{
  Module m = define_module("Testing");

  Class c = define_class<SomeClass>("SomeClass").
    define_constructor(Constructor<SomeClass>()).
    define_method("pair", &SomeClass::pair).
    define_method("pair=", &SomeClass::setPair);

  Object someClass = c.call("new");

  Object pair = someClass.call("pair");
  String name = pair.class_name();
  ASSERT_EQUAL("Std::Pair≺string‚ double≻", detail::From_Ruby<std::string>().convert(name));

  Class pairKlass1 = pair.class_of();
  Class pairKlass2 = Data_Type<std::pair<std::string, double>>::klass();
  ASSERT_EQUAL(pairKlass1, pairKlass2);

  Object result = pair.call("first");
  ASSERT_EQUAL("first value", detail::From_Ruby<std::string>().convert(result));

  result = pair.call("second");
  ASSERT_EQUAL(2.0, detail::From_Ruby<float>().convert(result));

  Object newPair = pairKlass1.call("new", "New value", 3.2);

  pair = someClass.call("pair=", newPair);

  result = newPair.call("first");
  ASSERT_EQUAL("New value", detail::From_Ruby<std::string>().convert(result));

  result = newPair.call("second");
  ASSERT_EQUAL(3.2, detail::From_Ruby<double>().convert(result));

  // Now register the pair again
  define_pair<std::string, double>("SomePair");
  std::string code = R"(pair = Std::SomePair.new('string', 2.0))";
  result = m.module_eval(code);
  ASSERT(result.is_instance_of(pair.class_of()));

  // And again in the module
  define_pair<std::string, double>("SomePair2");
  code = R"(pair = Std::SomePair2.new('string', 3.0))";
  result = m.module_eval(code);
  ASSERT(result.is_instance_of(pair.class_of()));
}

namespace
{
  // Type with no default constructor - like cv::detail::tracking::tbm::Track
  class NoDefault
  {
  public:
    NoDefault(int value) : value_(value) {}
    int value() const { return value_; }
  private:
    int value_;
  };
}

TESTCASE(PairNoDefaultConstructor)
{
  define_class<NoDefault>("NoDefault").
    define_constructor(Constructor<NoDefault, int>(), Arg("value")).
    define_method("value", &NoDefault::value);

  // This should compile and work even though NoDefault has no default constructor.
  // The pair's default constructor should be skipped, but the two-argument constructor should work.
  Class c = define_pair<const int, NoDefault>("IntNoDefaultPair");

  Object pair = c.call("new", 42, NoDefault(7));

  Object result = pair.call("first");
  ASSERT_EQUAL(42, detail::From_Ruby<int>().convert(result));

  result = pair.call("second");
  ASSERT_EQUAL(7, detail::From_Ruby<int>().convert(result.call("value")));
}

namespace
{
  struct SomeStruct
  {
    int32_t value = 5;
  };

  class PairClass
  {
  public:
    PairClass(std::string name) : name(name)
    {
    }
    std::string name;
  };
}

TESTCASE(ReferenceReturned)
{
  Class structKlass = define_class<SomeStruct>("SomeStruct").
    define_constructor(Constructor<SomeStruct>()).
    define_attr("value", &SomeStruct::value);

  define_pair<char, SomeStruct>("CharSomeStructPair");

  std::pair<char, SomeStruct> aPair;
  aPair.first = 'a';

  Data_Object<std::pair<char, SomeStruct>> rubyPair(&aPair);

  Object result = rubyPair.call("first");
  ASSERT_EQUAL('a', detail::From_Ruby<char>().convert(result));

  result = rubyPair.call("first=", 'b');
  ASSERT_EQUAL('b', aPair.first);

  result = rubyPair.call("first");
  ASSERT_EQUAL('b', detail::From_Ruby<char>().convert(result));

  Object rubyStruct = rubyPair.call("second");
  result = rubyStruct.call("value");
  ASSERT_EQUAL(5, detail::From_Ruby<int32_t>().convert(result));

  rubyStruct.call("value=", 8);
  ASSERT_EQUAL(8, aPair.second.value);

  rubyStruct = rubyPair.call("second");
  result = rubyStruct.call("value");
  ASSERT_EQUAL(8, detail::From_Ruby<int32_t>().convert(result));
}

TESTCASE(KeepAliveCopyConstructor)
{
  define_class<PairClass>("PairClass").
    define_constructor(Constructor<PairClass, std::string>()).
    define_attr("name", &PairClass::name, AttrAccess::Read);

  define_pair<PairClass*, PairClass*>("PairClassPtrPair");

  Module m = define_module("Testing");

  // Copy constructor is registered as initialize_copy (dup/clone)
  std::string code = R"(
    pair1 = Std::PairClassPtrPair.new(PairClass.new("first_val"), PairClass.new("second_val"))
    pair2 = pair1.dup
    pair1 = nil
    GC.start

    [pair2.first.name, pair2.second.name]
  )";

  Array result = m.module_eval(code);
  ASSERT_EQUAL(2, result.size());
  ASSERT_EQUAL("first_val", detail::From_Ruby<std::string>().convert(result[0].value()));
  ASSERT_EQUAL("second_val", detail::From_Ruby<std::string>().convert(result[1].value()));
}
