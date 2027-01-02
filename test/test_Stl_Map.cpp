#include <complex>
#include <memory>

#include "unittest.hpp"
#include "embed_ruby.hpp"
#include <rice/rice.hpp>
#include <rice/stl.hpp>

using namespace Rice;

TESTSUITE(Map);

namespace
{
  class MyClass;
}

SETUP(Map)
{
  embed_ruby();
}

TEARDOWN(Map)
{
  Data_Type<MyClass>::unbind();
  rb_gc_start();
}

namespace
{
  class MyClass
  {
  public:
    std::map<std::string, std::string> stringMap()
    {
      std::map<std::string, std::string> result{ {"One", "1"}, {"Two", "2"}, {"Three", "3"} };
      return result;
    }
  };
}

Class makeMapClass()
{
  Class c = define_class<MyClass>("MyClass").
    define_constructor(Constructor<MyClass>()).
    define_method("stringMap", &MyClass::stringMap);

  return c;
}

TESTCASE(StringMap)
{
  Module m = define_module("Testing");

  Class c = define_map<std::string, std::string>("StringMap");

  Object map = m.module_eval("$map = Std::StringMap.new");
  Object result = map.call("size");
  ASSERT_EQUAL(0, detail::From_Ruby<int32_t>().convert(result));

  m.module_eval("$map['a_key'] = 'a_value'");
  result = map.call("size");
  ASSERT_EQUAL(1, detail::From_Ruby<int32_t>().convert(result));

  m.module_eval("$map.clear");
  result = map.call("size");
  ASSERT_EQUAL(0, detail::From_Ruby<int32_t>().convert(result));
}

TESTCASE(WrongType)
{
  Module m = define_module("Testing");

  Class c = define_map<std::string, std::string>("StringMap");
  Object map = m.module_eval("$map = Std::StringMap.new");

  ASSERT_EXCEPTION_CHECK(
    Exception,
    m.module_eval("$map[1] = 'abc'"),
    ASSERT_EQUAL("wrong argument type Integer (expected String)", ex.what()));

  ASSERT_EXCEPTION_CHECK(
    Exception,
    m.module_eval("$map['abc'] = true"),
    ASSERT_EQUAL("wrong argument type true (expected String)", ex.what()));
}

TESTCASE(Empty)
{
  Module m = define_module("Testing");

  Class c = define_map<std::string, std::int32_t>("IntMap");
  Object map = c.call("new");

  Object result = map.call("size");
  ASSERT_EQUAL(0, detail::From_Ruby<int32_t>().convert(result));

  result = map.call("empty?");
  ASSERT_EQUAL(Qtrue, result.value());
}

TESTCASE(Include)
{
  Module m = define_module("Testing");

  Class c = define_map<std::string, std::int32_t>("IntMap");

  std::string code = R"(map = Std::IntMap.new
                        map["one"] = 1
                        map["two"] = 2
                        map)";

  Object map = m.module_eval(code);

  Object result = map.call("include?", "two");
  ASSERT_EQUAL(Qtrue, result.value());

  result = map.call("include?", "three");
  ASSERT_EQUAL(Qfalse, result.value());

  result = map.call("[]", "three");
  ASSERT(result.is_nil());
}

TESTCASE(Value)
{
  Module m = define_module("Testing");

  Class c = define_map<std::string, std::int32_t>("IntMap");
  Object map = c.call("new");
  map.call("[]=", "one", 1);
  map.call("[]=", "two", 2);

  Object result = map.call("value?", 2);
  ASSERT_EQUAL(Qtrue, result.value());

  result = map.call("value?", 4);
  ASSERT_EQUAL(Qfalse, result.value());
}

TESTCASE(ToString)
{
  Module m = define_module("Testing");

  Class c = define_map<std::string, std::int32_t>("IntMap");
  Object map = c.call("new");
  map.call("[]=", "one", 1);
  map.call("[]=", "two", 2);

  Object result = map.call("to_s");
  ASSERT_EQUAL("{one => 1, two => 2}", detail::From_Ruby<std::string>().convert(result));

  map.call("clear");

  result = map.call("to_s");
  ASSERT_EQUAL("{}", detail::From_Ruby<std::string>().convert(result));
}

TESTCASE(Update)
{
  Module m = define_module("Testing");

  Class c = define_map<std::string, std::string>("StringMap");
  Object map = c.call("new");
  map.call("[]=", "one", "original 1");
  map.call("[]=", "two", "original 2");

  Object result = map.call("size");
  ASSERT_EQUAL(2, detail::From_Ruby<int32_t>().convert(result));

  result = map.call("[]=", "two", "new 2");
  ASSERT_EQUAL("new 2", detail::From_Ruby<std::string>().convert(result));

  result = map.call("size");
  ASSERT_EQUAL(2, detail::From_Ruby<int32_t>().convert(result));

  result = map.call("[]", "two");
  ASSERT_EQUAL("new 2", detail::From_Ruby<std::string>().convert(result));
}

TESTCASE(Modify)
{
  Module m = define_module("Testing");

  Class c = define_map<std::string, int64_t>("Int64Map");
  Object map = c.call("new");

  Object result = map.call("[]=", "one", 3232323232);

  result = map.call("size");
  ASSERT_EQUAL(1, detail::From_Ruby<int32_t>().convert(result));

  result = map.call("delete", "one");
  ASSERT_EQUAL(3232323232, detail::From_Ruby<int64_t>().convert(result));

  result = map.call("size");
  ASSERT_EQUAL(0, detail::From_Ruby<int32_t>().convert(result));
}

TESTCASE(keysAndValues)
{
  Module m = define_module("Testing");

  Class c = define_map<std::string, int32_t>("Int32Map");
  Object map = c.call("new");

  map.call("[]=", "one", 1);
  map.call("[]=", "two", 2);
  map.call("[]=", "three", 3);

  // Keys returns a std::vector
  Data_Object<std::vector<std::string>> keys = map.call("keys");
  std::vector<std::string> expected_keys{ {"one", "three", "two"} };
  ASSERT_EQUAL(3u, keys->size());
  ASSERT_EQUAL(expected_keys[0], keys->operator[](0));
  ASSERT_EQUAL(expected_keys[1], keys->operator[](1));
  ASSERT_EQUAL(expected_keys[2], keys->operator[](2));

  // Keys returns a std::vector
  Data_Object<std::vector<std::int32_t>> values = map.call("values");
  std::vector<std::int32_t> expected_values{ {1, 3, 2} };
  ASSERT_EQUAL(3u, values->size());
  ASSERT_EQUAL(expected_values[0], values->operator[](0));
  ASSERT_EQUAL(expected_values[1], values->operator[](1));
  ASSERT_EQUAL(expected_values[2], values->operator[](2));
}

TESTCASE(CountBlock)
{
  define_map<int, int>("CountBlockMap");

  Module m = define_module("Testing");
  std::string code = R"(
    map = Std::CountBlockMap.new
    map.store(1, 10)
    map.store(2, 20)
    map.store(3, 30)
    [map.count, map.count(2), map.count { |pair| pair.second > 10 }]
  )";
  Array result = m.module_eval(code);
  ASSERT_EQUAL("[3, 1, 2]", result.inspect().str());
}

TESTCASE(CLone)
{
  Module m = define_module("Testing");

  Class c = define_map<std::string, double>("DoubleMap");
  Object object = c.call("new");

  object.call("[]=", "one", 11.1);
  object.call("[]=", "two", 22.2);
  std::map<std::string, double>& map = detail::From_Ruby<std::map<std::string, double>&>().convert(object);

  Object result = object.call("clone");
  std::map<std::string, double>& mapClone = detail::From_Ruby<std::map<std::string, double>&>().convert(result);

  ASSERT_EQUAL(map.size(), mapClone.size());
  ASSERT_EQUAL(map["one"], mapClone["one"]);
  ASSERT_EQUAL(map["two"], mapClone["two"]);

  mapClone["three"] = 33.3;
  ASSERT_NOT_EQUAL(map.size(), mapClone.size());
}

TESTCASE(CharPointers)
{
  Module m = define_module("Testing");
  m.define_module_function("char_pointer_map", []()
  {
    return std::map<const char*, const char*>{ { "key", "value" } };
  });

  Hash result = m.module_eval("Testing.char_pointer_map.to_h");
  ASSERT_EQUAL("value", String(result["key"].value()).str());
}

TESTCASE(Iterate)
{
  Module m = define_module("Testing");
  Class c = define_map<std::string, int>("IntMap");

  std::string code = R"(map = Std::IntMap.new
                        map["five"] = 5
                        map["six"] = 6
                        map["seven"] = 7

                        result = Hash.new
                        map.map do |pair|
                                    result[pair.first] = 2 * pair.second
                                  end
                        result)";

  Hash result = m.module_eval(code);
  ASSERT_EQUAL(3u, result.size());

  std::string result_string = result.to_s().str();
#if (RUBY_API_VERSION_MAJOR == 3 && RUBY_API_VERSION_MINOR >= 4) || RUBY_API_VERSION_MAJOR >= 4
  ASSERT_EQUAL("{\"five\" => 10, \"seven\" => 14, \"six\" => 12}", result_string);
#else
  ASSERT_EQUAL("{\"five\"=>10, \"seven\"=>14, \"six\"=>12}", result_string);
#endif
}

TESTCASE(ToEnum)
{
  Module m = define_module("Testing");
  Class c = define_map<std::string, int>("IntMap");

  std::string code = R"(map = Std::IntMap.new
                        map["five"] = 5
                        map["six"] = 6
                        map["seven"] = 7

                        result = Hash.new
                        map.each.each do |pair|
                                    result[pair.first] = 2 * pair.second
                                  end
                        result)";

  Hash result = m.module_eval(code);
  ASSERT_EQUAL(3u, result.size());

  std::string result_string = result.to_s().str();

#if (RUBY_API_VERSION_MAJOR == 3 && RUBY_API_VERSION_MINOR >= 4) || RUBY_API_VERSION_MAJOR >= 4
  ASSERT_EQUAL("{\"five\" => 10, \"seven\" => 14, \"six\" => 12}", result_string);
#else
  ASSERT_EQUAL("{\"five\"=>10, \"seven\"=>14, \"six\"=>12}", result_string);
#endif
}

TESTCASE(ToEnumSize)
{
  Module m = define_module("TestingModule");
  Class c = define_map<std::string, int>("IntMap");

  std::string code = R"(map = Std::IntMap.new
                        map["five"] = 5
                        map["six"] = 6
                        map["seven"] = 7
                        map["eight"] = 7
                        map)";

  Object map = m.module_eval(code);
  Object enumerable = map.call("each");
  Object result = enumerable.call("size");

  ASSERT_EQUAL(4, detail::From_Ruby<int>().convert(result));
}

namespace MapTest
{
  class NotComparable
  {
  public:
    NotComparable(uint32_t value) : value_(value)
    {
    };

    NotComparable() = default;

    uint32_t value_;
  };
}
using namespace MapTest;

TESTCASE(NotComparable)
{
  define_class<NotComparable>("NotComparable").
    define_constructor(Constructor<NotComparable, uint32_t>());

  Class c = define_map<std::string, NotComparable>("NotComparableMap");

  Object map = c.call("new");
  map.call("[]=", "one", NotComparable(1));
  map.call("[]=", "two", NotComparable(2));
  map.call("[]=", "three", NotComparable(3));

  Object result = map.call("include?", "two");
  ASSERT_EQUAL(Qtrue, result.value());

  result = map.instance_eval("respond_to?(:value?)");
  ASSERT_EQUAL(Qfalse, result.value());

  result = map.instance_eval("respond_to?(:has_value)");
  ASSERT_EQUAL(Qfalse, result.value());

  result = map.instance_eval("method(:==).owner == self.class");
  ASSERT_EQUAL(Qfalse, result.value());

  result = map.instance_eval("method(:eql?).owner == self.class");
  ASSERT_EQUAL(Qfalse, result.value());
}

TESTCASE(NotPrintable)
{
  define_class<NotComparable>("NotComparable").
    define_constructor(Constructor<NotComparable, uint32_t>());

  Class c = define_map<std::string, NotComparable>("NotComparableMap");

  Object map = c.call("new");
  map.call("[]=", "one", NotComparable(1));
  map.call("[]=", "two", NotComparable(2));
  map.call("[]=", "three", NotComparable(3));

  Object result = map.call("to_s");
  ASSERT_EQUAL("[Not printable]", detail::From_Ruby<std::string>().convert(result));
}

namespace
{
  // Type with no default constructor - verifies insert_or_assign works in []=
  class NoDefaultMap
  {
  public:
    NoDefaultMap(int value) : value_(value) {}
    int value() const { return value_; }

    bool operator==(const NoDefaultMap& other) const
    {
      return this->value_ == other.value_;
    }

  private:
    int value_;
  };
}

TESTCASE(NoDefaultConstructor)
{
  define_class<NoDefaultMap>("NoDefaultMap").
    define_constructor(Constructor<NoDefaultMap, int>(), Arg("value")).
    define_method("value", &NoDefaultMap::value);

  Class c = define_map<std::string, NoDefaultMap>("NoDefaultMap_Map");

  Object map = c.call("new");

  // Test []= (insert_or_assign) with non-default-constructible value
  map.call("[]=", "one", NoDefaultMap(1));
  map.call("[]=", "two", NoDefaultMap(2));

  Object result = map.call("size");
  ASSERT_EQUAL(2, detail::From_Ruby<int32_t>().convert(result));

  // Test [] access
  result = map.call("[]", "one");
  ASSERT_EQUAL(1, detail::From_Ruby<int>().convert(result.call("value")));

  // Test update existing key
  map.call("[]=", "one", NoDefaultMap(10));
  result = map.call("[]", "one");
  ASSERT_EQUAL(10, detail::From_Ruby<int>().convert(result.call("value")));

  result = map.call("size");
  ASSERT_EQUAL(2, detail::From_Ruby<int32_t>().convert(result));

  // Test delete
  result = map.call("delete", "two");
  ASSERT_EQUAL(2, detail::From_Ruby<int>().convert(result.call("value")));

  result = map.call("size");
  ASSERT_EQUAL(1, detail::From_Ruby<int32_t>().convert(result));
}

namespace MapTest
{
  class Comparable
  {
  public:
    Comparable() = default;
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
using namespace MapTest;

TESTCASE(Comparable)
{
  define_class<Comparable>("IsComparable").
    define_constructor(Constructor<Comparable, uint32_t>());

  Class c = define_map<std::string, Comparable>("ComparableMap");

  Object map = c.call("new");
  
  map.call("[]=", "one", Comparable(1));
  map.call("[]=", "two", Comparable(2));
  map.call("[]=", "three", Comparable(3));

  Object result = map.call("value?", Comparable(2));
  ASSERT_EQUAL(Qtrue, result.value());
}

TESTCASE(Printable)
{
  define_class<Comparable>("IsComparable").
    define_constructor(Constructor<Comparable, uint32_t>());

  Class c = define_map<std::string, Comparable>("ComparableMap");

  Object map = c.call("new");
  map.call("[]=", "one", Comparable(1));
  map.call("[]=", "two", Comparable(2));
  map.call("[]=", "three", Comparable(3));

  Object result = map.call("to_s");
  ASSERT_EQUAL("{one => Comparable(1), three => Comparable(3), two => Comparable(2)}", detail::From_Ruby<std::string>().convert(result));
}

namespace
{
  std::map<std::string, std::complex<double>> returnComplexMap()
  {
    std::complex<double> complex1(1, 1);
    std::complex<double> complex2(2, 2);
    std::complex<double> complex3(3, 3);

    std::map<std::string, std::complex<double>> result;
    result["one"] = complex1;
    result["two"] = complex2;
    result["three"] = complex3;
    return result;
  }

  std::map<std::string, std::complex<double>> passComplexMap(std::map<std::string, std::complex<double>>& complexes)
  {
    return complexes;
  }
}

TESTCASE(AutoRegisterReturn)
{
  define_global_function("return_complex_map", &returnComplexMap);

  Module m = define_module("Testing");
  Object map = m.module_eval("return_complex_map");
  ASSERT_EQUAL("Std::Map≺string‚ complex≺double≻≻",
               map.class_name().str());

  std::string code = R"(map = return_complex_map
                        complex = map['three']
                        complex == Complex(3, 3))";

  Object result = m.module_eval(code);
  ASSERT_EQUAL(Qtrue, result.value());

  // Now register the map again
  define_map<std::string, std::complex<double>>("ComplexMap");
  code = R"(map = Std::ComplexMap.new)";
  result = m.module_eval(code);
  ASSERT(result.is_instance_of(map.class_of()));
}

TESTCASE(AutoRegisterParameter)
{
  define_global_function("pass_complex_map", &passComplexMap);

  std::string code = R"(map = Std::Map≺string‚ complex≺double≻≻.new
                          map["four"] = Complex(4.0, 4.0)
                          map["five"] = Complex(5.0, 5.0)
                          pass_complex_map(map))";

  Module m = define_module("Testing");
  Object map = m.module_eval(code);

  Object result = map.call("size");
  ASSERT_EQUAL("Std::Map≺string‚ complex≺double≻≻",
               map.class_name().str());
  ASSERT_EQUAL(2, detail::From_Ruby<int32_t>().convert(result));

  std::map<std::string, std::complex<double>> complexes = detail::From_Ruby<std::map<std::string, std::complex<double>>>().convert(map);
  ASSERT_EQUAL(complexes["four"], std::complex<double>(4, 4));
  ASSERT_EQUAL(complexes["five"], std::complex<double>(5, 5));
}

namespace
{
  std::map<std::string, std::string> defaultMap(std::map<std::string, std::string> strings = {{"one", "value 1"}, {"two", "value 2"}, {"three", "value 3"}})
  {
    return strings;
  }
}

TESTCASE(DefaultValue)
{
  define_map<std::string, std::string>("StringMap");
  define_global_function("default_map", &defaultMap, Arg("strings") = std::map<std::string, std::string>{ {"one", "value 1"}, {"two", "value 2"}, {"three", "value 3"} });

  Module m = define_module("Testing");
  Object result = m.module_eval("default_map");
  std::map<std::string, std::string> actual = detail::From_Ruby<std::map<std::string, std::string>>().convert(result);

  std::map<std::string, std::string> expected{ {"one", "value 1"}, {"two", "value 2"}, {"three", "value 3"} };

  ASSERT_EQUAL(expected.size(), actual.size());
  ASSERT_EQUAL(expected["one"], actual["one"]);
  ASSERT_EQUAL(expected["two"], actual["two"]);
  ASSERT_EQUAL(expected["three"], actual["three"]);
}

namespace
{
  std::map<std::string, int> ints;
  std::map<std::string, float> floats;
  std::map<std::string, std::string> strings;

  void hashToMap(std::map<std::string, int> aInts, std::map<std::string, float> aFloats, std::map<std::string, std::string> aStrings)
  {
    ints = aInts;
    floats = aFloats;
    strings = aStrings;
  }

  void hashToMapRefs(std::map<std::string, int>& aInts, std::map<std::string, float>& aFloats, std::map<std::string, std::string>& aStrings)
  {
    ints = aInts;
    floats = aFloats;
    strings = aStrings;
  }

  void hashToMapPointers(std::map<std::string, int>* aInts, std::map<std::string, float>* aFloats, std::map<std::string, std::string>* aStrings)
  {
    ints = *aInts;
    floats = *aFloats;
    strings = *aStrings;
  }
}

TESTCASE(HashToMap)
{
  define_global_function("hash_to_map", &hashToMap);

  Module m = define_module("Testing");

  std::string code = R"(hash_to_map({"seven" => 7, 
                                     "nine" => 9,
                                     "million" => 1_000_000},
                                    {"forty nine" => 49.0, 
                                     "seventy eight" => 78.0,
                                     "nine hundred ninety nine" => 999.0},
                                    {"one" => "one", 
                                     "two" => "two",
                                     "three" => "three"}))";

  m.module_eval(code);

  ASSERT_EQUAL(3u, ints.size());
  ASSERT_EQUAL(7, ints["seven"]);
  ASSERT_EQUAL(9, ints["nine"]);
  ASSERT_EQUAL(1'000'000, ints["million"]);

  ASSERT_EQUAL(3u, floats.size());
  ASSERT_EQUAL(49.0, floats["forty nine"]);
  ASSERT_EQUAL(78.0, floats["seventy eight"]);
  ASSERT_EQUAL(999.0, floats["nine hundred ninety nine"]);

  ASSERT_EQUAL(3u, strings.size());
  ASSERT_EQUAL("one", strings["one"]);
  ASSERT_EQUAL("two", strings["two"]);
  ASSERT_EQUAL("three", strings["three"]);
}

TESTCASE(HashToMapRefs)
{
  define_global_function("hash_to_map_refs", &hashToMapRefs);

  Module m = define_module("Testing");

  std::string code = R"(hash_to_map_refs({"eight" => 8, 
                                          "ten" => 10,
                                          "million one" => 1_000_001},
                                         {"fifty" => 50.0, 
                                          "seventy nine" => 79.0,
                                          "one thousand" => 1_000.0},
                                         {"eleven" => "eleven", 
                                          "twelve" => "twelve",
                                          "thirteen" => "thirteen"}))";
  m.module_eval(code);

  ASSERT_EQUAL(3u, ints.size());
  ASSERT_EQUAL(8, ints["eight"]);
  ASSERT_EQUAL(10, ints["ten"]);
  ASSERT_EQUAL(1'000'001, ints["million one"]);

  ASSERT_EQUAL(3u, floats.size());
  ASSERT_EQUAL(50.0, floats["fifty"]);
  ASSERT_EQUAL(79.0, floats["seventy nine"]);
  ASSERT_EQUAL(1'000.0, floats["one thousand"]);

  ASSERT_EQUAL(3u, strings.size());
  ASSERT_EQUAL("eleven", strings["eleven"]);
  ASSERT_EQUAL("twelve", strings["twelve"]);
  ASSERT_EQUAL("thirteen", strings["thirteen"]);
}

TESTCASE(HashToMapPointers)
{
  define_global_function("hash_to_map_pointers", &hashToMapPointers);

  Module m = define_module("Testing");

  std::string code = R"(hash_to_map_pointers({"nine" => 9, 
                                              "eleven" => 11,
                                              "million two" => 1_000_002},
                                             {"fifty one" => 51.0, 
                                              "eighty" => 80.0,
                                              "one thousand one" => 1_001.0},
                                             {"fourteen" => "fourteen", 
                                              "fifteen" => "fifteen",
                                              "sixteen" => "sixteen"}))";

  m.module_eval(code);

  ASSERT_EQUAL(3u, ints.size());
  ASSERT_EQUAL(9, ints["nine"]);
  ASSERT_EQUAL(11, ints["eleven"]);
  ASSERT_EQUAL(1'000'002, ints["million two"]);

  ASSERT_EQUAL(3u, floats.size());
  ASSERT_EQUAL(51.0, floats["fifty one"]);
  ASSERT_EQUAL(80.0, floats["eighty"]);
  ASSERT_EQUAL(1'001.0, floats["one thousand one"]);

  ASSERT_EQUAL(3u, strings.size());
  ASSERT_EQUAL("fourteen", strings["fourteen"]);
  ASSERT_EQUAL("fifteen", strings["fifteen"]);
  ASSERT_EQUAL("sixteen", strings["sixteen"]);
}

TESTCASE(HashToMapWrongTypes)
{
  define_global_function("hash_to_map", &hashToMap);

  Module m = define_module("Testing");

  std::string code = R"(hash_to_map({"seven" => 7, 
                                     "nine" => 9,
                                     "million" => 1_000_000},
                                    {"forty nine" => 49.0, 
                                     "seventy eight" => 78.0,
                                     "nine hundred ninety nine" => 999.0},
                                    {"one" => 50.0, 
                                     "two" => 79.0,
                                     "three" => 1000.0}))";

  ASSERT_EXCEPTION_CHECK(
    Exception,
    m.module_eval(code),
    ASSERT_EQUAL("wrong argument type Float (expected String)", ex.what())
  );
}

TESTCASE(HashToMapMixedTypes)
{
  define_global_function("hash_to_map", &hashToMap);

  Module m = define_module("Testing");

  std::string code = R"(hash_to_map({"seven" => 7, 
                                     "nine" => "nine",
                                     "million" => true},
                                    {"forty nine" => 49.0, 
                                     "seventy eight" => 78.0,
                                     "nine hundred ninety nine" => 999.0},
                                    {"one" => "one", 
                                     "two" => "two",
                                     "three" => "three"}))";

  ASSERT_EXCEPTION_CHECK(
    Exception,
    m.module_eval(code),
    ASSERT_EQUAL("no implicit conversion of String into Integer", ex.what())
  );
}

TESTCASE(MapToHash)
{
  Module m = define_module("Testing");
  Class c = makeMapClass();

  std::string code = R"(my_class = MyClass.new
                        map = my_class.stringMap
                        hash = map.to_h)";

  Hash hash = m.module_eval(code);
  ASSERT_EQUAL(3u, hash.size());
  
  ASSERT_EQUAL("1", detail::From_Ruby<std::string>().convert(hash["One"].value()));
  ASSERT_EQUAL("2", detail::From_Ruby<std::string>().convert(hash["Two"].value()));
  ASSERT_EQUAL("3", detail::From_Ruby<std::string>().convert(hash["Three"].value()));
}

namespace MapTest
{
  class MyClass2
  {
  public:
    MyClass2(std::string name): name(name)
    {
    }
    std::string name;
  };
}
using namespace MapTest;

TESTCASE(KeepAlive)
{
  Class c = define_class<MyClass2>("MyClass2").
    define_constructor(Constructor<MyClass2, std::string>()).
    define_attr("name", &MyClass2::name, AttrAccess::Read);

  define_map<std::string, MyClass2*>("MyClass2PointerMap");

  Module m = define_module("Testing");

  std::string code = R"(
    map = Std::MyClass2PointerMap.new

    # Test []=
    map["one"] = MyClass2.new("instance1")
    map["two"] = MyClass2.new("instance2")
    map["three"] = MyClass2.new("instance3")

    GC.start

    names = []
    map.each do |pair|
      names << pair.second.name
    end
    names.sort
  )";

  Array result = m.module_eval(code);
  ASSERT_EQUAL(3, result.size());
  ASSERT_EQUAL("instance1", detail::From_Ruby<std::string>().convert(result[0].value()));
  ASSERT_EQUAL("instance2", detail::From_Ruby<std::string>().convert(result[1].value()));
  ASSERT_EQUAL("instance3", detail::From_Ruby<std::string>().convert(result[2].value()));
}

TESTCASE(KeepAliveCopyConstructor)
{
  Class c = define_class<MyClass2>("MyClass2").
    define_constructor(Constructor<MyClass2, std::string>()).
    define_attr("name", &MyClass2::name, AttrAccess::Read);

  define_map<std::string, MyClass2*>("MyClass2PointerMap");

  Module m = define_module("Testing");

  std::string code = R"(
    def self.make_dup
      map1 = Std::MyClass2PointerMap.new
      map1["one"] = MyClass2.new("instance1")
      map1["two"] = MyClass2.new("instance2")
      map1.dup
    end

    map2 = self.make_dup
    GC.start

    names = []
    map2.each do |pair|
      names << pair.second.name
    end
    names.sort
  )";

  Array result = m.module_eval(code);
  ASSERT_EQUAL(2, result.size());
  ASSERT_EQUAL("instance1", detail::From_Ruby<std::string>().convert(result[0].value()));
  ASSERT_EQUAL("instance2", detail::From_Ruby<std::string>().convert(result[1].value()));
}

TESTCASE(Count)
{
  define_map<std::string, int>("StringIntMap");
  Module m = define_module("CountTest");

  std::string code = R"(map = Std::StringIntMap.new
                        map["one"] = 1
                        map["two"] = 2
                        [map.count, map.count("two"), map.count("nine")])";
  Array result = m.module_eval(code);
  ASSERT_EQUAL("[2, 1, 0]", result.inspect().str());
}

namespace
{
  // Keeps track of which instances have not been freed
  class Song
  {
  public:
    static inline std::set<const Song*> songs;

    Song() { songs.insert(this); }
    Song(const Song&) { songs.insert(this); }
    Song& operator=(const Song&) = default;
    ~Song() { songs.erase(this); }

    bool freed() const { return songs.count(this) == 0; }
    bool operator==(const Song& other) const { return this == &other; }
  };
}

TESTCASE(ElementsKeepCollectionAlive)
{
  define_class<Song>("Song")
    .define_constructor(Constructor<Song>())
    .define_method("freed?", &Song::freed);

  define_pair<int, Song>("SongPair");
  define_pair<Song*, Song*>("SongPointerPair");
  define_map<int, Song*>("SongMap");
  define_unordered_map<int, Song*>("SongUnorderedMap");
  define_multimap<int, Song*>("SongMultimap");
  define_vector<Song>("SongVector");
  define_vector<Song*>("SongPointerVector");

  Module m = define_module("Testing");
  for (std::string expression : {
    "Std::SongPair.new(1, Song.new).second",
    "Std::SongPointerPair.new(Song.new, Song.new).first",
    "Std::SongPointerPair.new(Song.new, Song.new).second",
    "map = Std::SongMap.new; map[1] = Song.new; map[1]",
    "map = Std::SongMap.new; map[1] = Song.new; map.values[0]",
    "map = Std::SongMap.new; map[1] = Song.new; map.delete(1)",
    "map = Std::SongMap.new; map[1] = Song.new; map.each { |pair| return pair.second }",
    "map = Std::SongMap.new; map.store(1, Song.new)",
    "map = Std::SongUnorderedMap.new; map[1] = Song.new; map[1]",
    "map = Std::SongUnorderedMap.new; map[1] = Song.new; map.values[0]",
    "map = Std::SongUnorderedMap.new; map[1] = Song.new; map.delete(1)",
    "map = Std::SongUnorderedMap.new; map.store(1, Song.new)",
    "map = Std::SongMultimap.new; map.insert(1, Song.new); map[1][0]",
    "map = Std::SongMultimap.new; map.insert(1, Song.new); map.values[0]",
    "map = Std::SongMultimap.new; map.insert(1, Song.new); map.delete(1)",
    "map = Std::SongMultimap.new; map.insert(1, Song.new)",
    "vector = Std::SongVector.new; vector << Song.new; vector[0, 1][0]",
    "vector = Std::SongPointerVector.new; vector << Song.new; vector[0, 1][0]",
    "vector = Std::SongPointerVector.new; vector << Song.new; vector.pop",
    "vector = Std::SongPointerVector.new; vector << Song.new; vector.delete_at(0)",
    "vector = Std::SongPointerVector.new; vector << Song.new; vector.delete(vector[0])" })
  {
    std::string code = R"(
      def self.song
        )" + expression + R"(
      end

      songs = 100.times.map { song }
      3.times { GC.start }
      songs.count(&:freed?)
    )";
    Object freed = m.module_eval(code);
    ASSERT_EQUAL(0, detail::From_Ruby<int>().convert(freed));
  }
}

TESTCASE(PointerKeys)
{
  define_class<Song>("Song")
    .define_constructor(Constructor<Song>())
    .define_method("freed?", &Song::freed);

  define_map<Song*, int>("SongKeyMap");
  define_unordered_map<Song*, int>("SongKeyUnorderedMap");
  define_multimap<Song*, int>("SongKeyMultimap");

  Module m = define_module("Testing");
  for (std::string klass : { "SongKeyMap", "SongKeyUnorderedMap", "SongKeyMultimap" })
  {
    std::string insert = klass == "SongKeyMultimap" ? "insert" : "store";
    std::string code = R"(
      song = Song.new
      map = Std::)" + klass + R"(.new
      map.)" + insert + R"((song, 5)
      pair = map.first
      result = [map[song], map.include?(song), map.include?(Song.new), map.count(song), map.keys.size, pair.second,
                pair.respond_to?(:first=), map.delete(song), map.size]
      result.flatten.inspect
    )";
    String result = m.module_eval(code);
    ASSERT_EQUAL("[5, true, false, 1, 1, 5, false, 5, 0]", result.str());

    // The map keeps its keys alive, and the keys keep the map alive
    for (std::string access : { "map", "map.keys[0]", "map.first.first" })
    {
      code = R"(
        def self.song_key
          map = Std::)" + klass + R"(.new
          map.)" + insert + R"((Song.new, 5)
          )" + access + R"(
        end

        keys = 100.times.map { song_key }
        3.times { GC.start }
        keys.count { |key| (key.is_a?(Song) ? key : key.first.first).freed? }
      )";
      Object freed = m.module_eval(code);
      ASSERT_EQUAL(0, detail::From_Ruby<int>().convert(freed));
    }
  }
}

TESTCASE(PointerKeysFromHash)
{
  define_class<Song>("Song")
    .define_constructor(Constructor<Song>());

  Module m = define_module("Testing");
  m.define_module_function("sum_songs", [](std::map<Song*, int> map)
  {
    int result = 0;
    for (const auto& pair : map)
    {
      result += pair.second;
    }
    return result;
  });

  Object sum = m.module_eval("Testing.sum_songs({ Song.new => 2, Song.new => 3 })");
  ASSERT_EQUAL(5, detail::From_Ruby<int>().convert(sum));
}

TESTCASE(NilPointer)
{
  Module m = define_module("TestingNilMap");
  m.define_module_function("size", [](std::map<std::string, int>* collection) -> int
  {
    return collection ? (int)collection->size() : -1;
  });

  Array result = m.module_eval(R"([size(nil), size({"one" => 1, "two" => 2})])");
  ASSERT_EQUAL("[-1, 2]", result.inspect().c_str());
}
