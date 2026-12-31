#include <assert.h>

#include "unittest.hpp"
#include "embed_ruby.hpp"
#include <rice/rice.hpp>
#include <rice/stl.hpp>

using namespace Rice;

TESTSUITE(Attribute);

namespace
{
  class MyClass2;
  class SomeClass;
}

SETUP(Attribute)
{
  embed_ruby();
}

TEARDOWN(Attribute)
{
  Rice::detail::Registries::instance.types.clearUnverifiedTypes();
  Data_Type<MyClass2>::unbind();
  Data_Type<SomeClass>::unbind();
  rb_gc_start();
}

namespace
{
  class MyClass2
  {
  public:
    MyClass2(int value) : value(value)
    {
    }

    ~MyClass2()
    {
      value = -1;
    }

    int value = 0;
  };

  class SomeClass
  {
  };

  class NotAssignable
  {
  public:
    NotAssignable() = default;
    NotAssignable(const NotAssignable&) = default;
    NotAssignable& operator=(const NotAssignable&) = delete;
  };

  class NotCopyable
  {
  public:
    NotCopyable() = default;
    NotCopyable(const NotCopyable&) = delete;
  };

  enum OldEnum
  {
    OldValue1,
    OldValue2
  };

  enum class NewEnum
  {
    NewValue1,
    NewValue2
  };

  struct DataStruct
  {
    static inline float staticFloat = 1.0;
    static inline const std::string staticString = "Static string";
    static inline SomeClass someClassStatic;

    std::string readWriteString = "Read Write";
    int writeInt = 0;
    const char* chars = "Some chars!";
    const char* readChars = "Read some chars!";
    const int constInt = 5;
    SomeClass someClass;
    NotAssignable notAssignable;
    NotCopyable notCopyable;
    char buf[2] = { '0', '1' };
    std::vector<int> vectors[2] = { std::vector<int>{2}, std::vector<int>{3} };
    OldEnum oldEnum = OldValue1;
    NewEnum newEnum = NewEnum::NewValue1;
    MyClass2* myClass2 = nullptr;

    std::string inspect()
    {
      return "";
    }
  };

  bool globalBool = true;
  const DataStruct* globalStruct = new DataStruct();

  class VecStruct
  {
  public:
    std::vector<double> vector;

    VecStruct(std::vector<double> aVector) : vector(aVector)
    {
    }

    size_t vecSize()
    {
      return this->vector.size();
    }
  };

} // namespace

TESTCASE(attributes)
{
  Class c = define_class<DataStruct>("DataStruct")
    .define_constructor(Constructor<DataStruct>())
    .define_method("inspect", &DataStruct::inspect)
    .define_attr("chars", &DataStruct::chars)
    .define_attr("read_chars", &DataStruct::readChars, Rice::AttrAccess::Read)
    .define_attr("write_int", &DataStruct::writeInt, Rice::AttrAccess::Write)
    .define_attr("read_write_string", &DataStruct::readWriteString);

  Object o = c.call("new");
  DataStruct* dataStruct = detail::From_Ruby<DataStruct*>().convert(o);

  Object result = o.call("chars");
  ASSERT_EQUAL("Some chars!", detail::From_Ruby<char*>().convert(result));
  
  o.call("chars=", "New chars!");
  result = o.call("chars");
  ASSERT_EQUAL("New chars!", detail::From_Ruby<char*>().convert(result));

  // Test readonly attribute
  result = o.call("read_chars");
  ASSERT_EQUAL("Read some chars!", detail::From_Ruby<char*>().convert(result));

  ASSERT_EXCEPTION_CHECK(
    Exception,
    o.call("read_char=", "some text"),
    ASSERT_MATCH(R"(undefined method (`|')read_char=')", ex.what())
  );
  
  // Test writeonly attribute
  result = o.call("write_int=", 5);
  ASSERT_EQUAL(5, detail::From_Ruby<int>().convert(result.value()));
  ASSERT_EQUAL(5, dataStruct->writeInt);

  ASSERT_EXCEPTION_CHECK(
    Exception,
    o.call("write_int", 3),
    ASSERT_MATCH(R"(undefined method (`|')write_int')", ex.what())
  );

  // Test readwrite attribute
  result = o.call("read_write_string=", "Set a string");
  ASSERT_EQUAL("Set a string", detail::From_Ruby<std::string>().convert(result.value()));
  ASSERT_EQUAL("Set a string", dataStruct->readWriteString);

  result = o.call("read_write_string");
  ASSERT_EQUAL("Set a string", detail::From_Ruby<std::string>().convert(result.value()));
}

TESTCASE(Enums)
{
  static Enum<OldEnum> oldEnum = define_enum<OldEnum>("OldEnum")
    .define_value("OldValue1", OldValue1)
    .define_value("OldValue2", OldValue2);

  static Enum<NewEnum> newEnum = define_enum<NewEnum>("NewEnum")
    .define_value("NewValue1", NewEnum::NewValue1)
    .define_value("NewValue2", NewEnum::NewValue2);

  Class c = define_class<DataStruct>("DataStruct")
    .define_constructor(Constructor<DataStruct>())
    .define_attr("oldEnum", &DataStruct::oldEnum)
    .define_attr("newEnum", &DataStruct::newEnum);

  Rice::detail::Registries::instance.types.validateTypes();

  Object o = c.call("new");
  DataStruct* dataStruct = detail::From_Ruby<DataStruct*>().convert(o);
  ASSERT_NOT_EQUAL(nullptr, dataStruct);

  Object result = o.call("oldEnum");
  ASSERT_EQUAL(OldValue1, detail::From_Ruby<OldEnum>().convert(result));

  o.call("oldEnum=", OldValue2);
  result = o.call("oldEnum");
  ASSERT_EQUAL(OldValue2, detail::From_Ruby<OldEnum>().convert(result));

  result = o.call("newEnum");
  ASSERT_EQUAL(NewEnum::NewValue1, detail::From_Ruby<NewEnum>().convert(result));

  o.call("newEnum=", NewEnum::NewValue2);
  result = o.call("newEnum");
  ASSERT_EQUAL(NewEnum::NewValue2, detail::From_Ruby<NewEnum>().convert(result));
}

TESTCASE(Array)
{
  Module m = define_module("Testing");

  Class c = define_class<DataStruct>("DataStruct")
    .define_constructor(Constructor<DataStruct>())
    .define_attr("buf", &DataStruct::buf, Rice::AttrAccess::Read);

  Rice::detail::Registries::instance.types.validateTypes();

  Object o = c.call("new");
  DataStruct* dataStruct = detail::From_Ruby<DataStruct*>().convert(o);
  ASSERT_NOT_EQUAL(nullptr, dataStruct);

  Object result = o.call("buf");
  ASSERT_EQUAL("01", detail::From_Ruby<std::string>().convert(result));
}

TESTCASE(vector)
{
  // See https ://github.com/ruby-rice/rice/issues/283
  Module m = define_module("Testing");

  define_class<VecStruct>("VecStruct")
    .define_constructor(Constructor<VecStruct, std::vector<double>>())
    .define_attr("vector", &VecStruct::vector, Rice::AttrAccess::Read)
    .define_method("vector_size", &VecStruct::vecSize);

  Rice::detail::Registries::instance.types.validateTypes();

  std::string code = R"(struct = VecStruct.new([1, 2])
                        # Access the attribute
                        array =  struct.vector.to_a
                        struct.vector_size)";

  Object result = m.module_eval(code);
  ASSERT_EQUAL(2, detail::From_Ruby<int>().convert(result));
}

TESTCASE(arrayOfvector)
{
  Module m = define_module("Testing");

  Class c = define_class<DataStruct>("DataStruct")
    .define_constructor(Constructor<DataStruct>())
    .define_attr("vectors", &DataStruct::vectors, Rice::AttrAccess::Read);

  Rice::detail::Registries::instance.types.validateTypes();

  std::string code = R"(struct = DataStruct.new
                        struct.vectors.class.name)";

  Object result = m.module_eval(code);
  ASSERT_EQUAL("Rice::Buffer≺vector≺int≻≻", detail::From_Ruby<char*>().convert(result));

  code = R"(struct = DataStruct.new
            struct.vectors[0].class.name)";

  result = m.module_eval(code);
  ASSERT_EQUAL("Std::Vector≺int≻", detail::From_Ruby<char*>().convert(result));

  code = R"(struct = DataStruct.new
            struct.vectors[1].first)";

  result = m.module_eval(code);
  ASSERT_EQUAL(3, detail::From_Ruby<int>().convert(result));
}

TESTCASE(const_attribute)
{
  Data_Type<DataStruct> c = define_class<DataStruct>("DataStruct")
    .define_constructor(Constructor<DataStruct>());

  // This now fails at compile time
  // ASSERT_EXCEPTION_CHECK(
  //  std::exception,
  //  c.define_attr("const_int", &DataStruct::constInt),
  //  ASSERT_EQUAL(ex.what(), "Cannot define attribute writer for a const attribute: const_int")
  //);

  c.define_attr("const_int", &DataStruct::constInt, AttrAccess::Read);
  Data_Object<DataStruct> o = c.call("new");
    
  ASSERT_EXCEPTION_CHECK(
    Exception,
    o.call("const_int=", 5),
    ASSERT_MATCH(R"(undefined method (`|')const_int=')", ex.what())
  );
}

TESTCASE(not_assignable)
{
  Class notAssignableClass = define_class<NotAssignable>("NotAssignable")
    .define_constructor(Constructor<NotAssignable>());
    
  Data_Type<DataStruct> c = define_class<DataStruct>("DataStruct")
    .define_constructor(Constructor<DataStruct>());

  // Now fails at compile time
  // ASSERT_EXCEPTION_CHECK(
  //  std::exception,
  //  c.define_attr("not_assignable", &DataStruct::notAssignable),
  //  ASSERT_EQUAL(ex.what(), "Cannot define attribute writer for a non assignable attribute: not_assignable")
  //);

  c.define_attr("not_assignable", &DataStruct::notAssignable, AttrAccess::Read);
  Object notAssignable = notAssignableClass.call("new");

  Object dataStruct = c.call("new");
  
  ASSERT_EXCEPTION_CHECK(
    Exception,
    dataStruct.call("not_assignable=", notAssignable),
    ASSERT_MATCH(R"(undefined method (`|')not_assignable=')", ex.what())
  );
}

TESTCASE(not_copyable)
{
  Class notCopyableClass = define_class<NotCopyable>("NotCopyable")
    .define_constructor(Constructor<NotCopyable>());

  Data_Type<DataStruct> c = define_class<DataStruct>("DataStruct")
    .define_constructor(Constructor<DataStruct>());

  // This is now  a compile time error
  //ASSERT_EXCEPTION_CHECK(
  //  std::exception,
  //  c.define_attr("not_copyable", &DataStruct::notCopyable),
  //  ASSERT_EQUAL(ex.what(), "Cannot define attribute writer for a non copy constructible attribute: not_copyable")
  //);

  c.define_attr("not_copyable", &DataStruct::notCopyable, AttrAccess::Read);
  Object notCopyable = notCopyableClass.call("new");

  Object dataStruct = c.call("new");

  ASSERT_EXCEPTION_CHECK(
    Exception,
    dataStruct.call("not_assignable=", notCopyable),
    ASSERT_MATCH(R"(undefined method (`|')not_assignable=')", ex.what())
  );
}

TESTCASE(static_attributes)
{
  Class c = define_class<DataStruct>("DataStruct")
    .define_constructor(Constructor<DataStruct>())
    .define_singleton_attr("static_float", &DataStruct::staticFloat, Rice::AttrAccess::ReadWrite)
    .define_singleton_attr("static_string", &DataStruct::staticString, Rice::AttrAccess::Read);

  // Test readwrite attribute
  Object result = c.call("static_float=", 7.0);
  ASSERT_EQUAL(7.0, detail::From_Ruby<float>().convert(result.value()));
  ASSERT_EQUAL(7.0, DataStruct::staticFloat);
  result = c.call("static_float");
  ASSERT_EQUAL(7.0, detail::From_Ruby<float>().convert(result.value()));

  result = c.call("static_string");
  ASSERT_EQUAL("Static string", detail::From_Ruby<std::string>().convert(result.value()));

  ASSERT_EXCEPTION_CHECK(
    Exception,
    c.call("static_string=", true),
    ASSERT_MATCH(R"(undefined method (`|')static_string=')", ex.what())
  );
}

TESTCASE(global_attributes)
{
  Class c = define_class<DataStruct>("DataStruct")
    .define_constructor(Constructor<DataStruct>())
    .define_singleton_attr("global_bool", &globalBool, Rice::AttrAccess::ReadWrite)
    .define_singleton_attr("global_struct", &globalStruct, Rice::AttrAccess::Read);

  Object result = c.call("global_bool=", false);
  ASSERT_EQUAL(Qfalse, result.value());
  ASSERT_EQUAL(false, globalBool);
  result = c.call("global_bool");
  ASSERT_EQUAL(Qfalse, result.value());

  result = c.call("global_struct");
  DataStruct* aStruct = detail::From_Ruby<DataStruct*>().convert(result.value());
  ASSERT_EQUAL(aStruct, globalStruct);
}

TESTCASE(not_defined)
{
  Data_Type<DataStruct> c = define_class<DataStruct>("DataStruct");

#ifdef _MSC_VER
  const char* message = "The following types are not registered with Rice:\n  class `anonymous namespace'::SomeClass\n";
#else
  const char* message = "The following types are not registered with Rice:\n  (anonymous namespace)::SomeClass\n";
#endif

  c.define_singleton_attr("some_class_static", &DataStruct::someClassStatic);

  ASSERT_EXCEPTION_CHECK(
    std::invalid_argument,
    Rice::detail::Registries::instance.types.validateTypes(),
    ASSERT_EQUAL(message, ex.what())
  );

#ifdef _MSC_VER
  message = "Type is not registered with Rice: class `anonymous namespace'::SomeClass";
#else
  message = "Type is not registered with Rice: (anonymous namespace)::SomeClass";
#endif

  ASSERT_EXCEPTION_CHECK(
    Rice::Exception,
    c.call("some_class_static"),
    ASSERT_EQUAL(message, ex.what())
  );

  c.define_attr("some_class", &DataStruct::someClass);
  Object o = c.call("new");
  ASSERT_EXCEPTION_CHECK(
    Rice::Exception,
    o.call("some_class"),
    ASSERT_EQUAL(message, ex.what())
  );
}

namespace
{
  class Counter
  {
  public:
    Counter() = default;

    Counter(int i): value(i)
    {
    }

    int value;
  };

  struct BufferAttrs
  {
    BufferAttrs() : stringArray{"one", "two", "three"}
    {
      this->buffer = new unsigned char[4]{'a', 'b', 'c', '\0'};
      this->countersBuffer = new Counter[2]{ 0, 1 };
    }

    ~BufferAttrs()
    {
      delete[] this->buffer;
      delete[] this->countersBuffer;
    }

    inline static float floatArray[3] = {1.0, 2.0, 3.0};
    std::string stringArray[3];
    unsigned char* buffer = nullptr;
    Counter counters[2];
    Counter* countersBuffer = nullptr;
  };
}

TESTCASE(ArrayStaticAttribute)
{
  Module m = define_module("Testing");

  Class c = define_class<BufferAttrs>("BufferAttrs")
    .define_constructor(Constructor<BufferAttrs>())
    .define_singleton_attr("floats", &BufferAttrs::floatArray, Rice::AttrAccess::Read);

  std::string code = R"(BufferAttrs.floats.class)";
  Class klass = (Class)m.module_eval(code);
  ASSERT_EQUAL("Rice::Buffer≺float≻", klass.name().c_str());
}

TESTCASE(ArrayAttribute)
{
  Module m = define_module("Testing");

  Class c = define_class<BufferAttrs>("BufferAttrs")
    .define_constructor(Constructor<BufferAttrs>())
    .define_attr("strings", &BufferAttrs::stringArray, Rice::AttrAccess::Read);

  std::string code = R"(struct = BufferAttrs.new
                        struct.strings.class)";
  Class klass = (Class)m.module_eval(code);
  ASSERT_EQUAL("Rice::Buffer≺string≻", klass.name().c_str());
}

TESTCASE(BufferAttribute)
{
  Module m = define_module("Testing");

  Class c = define_class<BufferAttrs>("BufferAttrs")
    .define_constructor(Constructor<BufferAttrs>())
    .define_attr("buffer", &BufferAttrs::buffer, Rice::AttrAccess::Read, ReturnBuffer());

  std::string code = R"(struct = BufferAttrs.new
                        struct.buffer.class)";
  Class klass = (Class)m.module_eval(code);
  ASSERT_EQUAL("Rice::Pointer≺unsigned char≻", klass.name().c_str());
}

TESTCASE(CounterArrayAttribute)
{
  Module m = define_module("Testing");

  define_class<Counter>("Counter")
    .define_attr("value", &Counter::value, Rice::AttrAccess::Read);

  define_class<BufferAttrs>("BufferAttrs")
    .define_constructor(Constructor<BufferAttrs>())
    .define_attr("counters", &BufferAttrs::counters, Rice::AttrAccess::Read);

  std::string code = R"(struct = BufferAttrs.new
                        struct.counters.class)";
  Class klass = (Class)m.module_eval(code);
  ASSERT_EQUAL("Rice::Buffer≺AnonymousNamespace꞉꞉Counter≻", klass.name().c_str());
}

TESTCASE(CounterBufferAttribute)
{
  Module m = define_module("Testing");

  define_class<Counter>("Counter")
    .define_attr("value", &Counter::value, Rice::AttrAccess::Read);

  define_class<BufferAttrs>("BufferAttrs")
    .define_constructor(Constructor<BufferAttrs>())
    .define_attr("counters_buffer", &BufferAttrs::countersBuffer, Rice::AttrAccess::Read, ReturnBuffer());

  std::string code = R"(struct = BufferAttrs.new
                        struct.counters_buffer.class)";
  Class klass = (Class)m.module_eval(code);
  ASSERT_EQUAL("Rice::Pointer≺AnonymousNamespace꞉꞉Counter≻", klass.name().c_str());
}

TESTCASE(TakeOwnership)
{
  Module m = define_module("Testing");

  define_class<MyClass2>("MyClass2")
    .define_constructor(Constructor<MyClass2, int>());

  define_class<DataStruct>("DataStruct")
    .define_constructor(Constructor<DataStruct>())
    .define_attr("my_class2", &DataStruct::myClass2, Rice::AttrAccess::ReadWrite, Arg("value").takeOwnership());

  // Create DataStruct, create MyClass2, assign it, nil it, GC, then verify MyClass2 is still alive
  std::string code = R"(
    data_struct = DataStruct.new
    my_class2 = MyClass2.new(42)
    data_struct.my_class2 = my_class2
    my_class2 = nil
    GC.start
    data_struct
  )";

  Data_Object<DataStruct> dataStruct = m.module_eval(code);

  // This should work because ownership was transferred - MyClass2 is now owned by C++
  ASSERT_NOT_EQUAL(nullptr, dataStruct->myClass2);
  ASSERT_EQUAL(42, dataStruct->myClass2->value);
}

TESTCASE(KeepAlive)
{
  Module m = define_module("Testing");

  define_class<MyClass2>("MyClass2")
    .define_constructor(Constructor<MyClass2, int>());

  define_class<DataStruct>("DataStruct")
    .define_constructor(Constructor<DataStruct>())
    .define_attr("my_class2", &DataStruct::myClass2, Rice::AttrAccess::ReadWrite, Arg("value").keepAlive());

  // Create DataStruct, create MyClass2, assign it, nil it, GC, then verify MyClass2 is still alive
  std::string code = R"(
    data_struct = DataStruct.new
    my_class2 = MyClass2.new(43)
    data_struct.my_class2 = my_class2
    my_class2 = nil
    GC.start
    data_struct
  )";

  Data_Object<DataStruct> dataStruct = m.module_eval(code);

  // This should work because keepAlive prevents MyClass2 from being GC'd
  ASSERT_NOT_EQUAL(nullptr, dataStruct->myClass2);
  ASSERT_EQUAL(43, dataStruct->myClass2->value);
}

namespace
{
  struct FuncPtrStruct
  {
    int (*callback)(int) = nullptr;
  };
}

TESTCASE(function_pointer_attribute)
{
  Module m = define_module("Testing");

  Class c = define_class<FuncPtrStruct>("FuncPtrStruct")
    .define_constructor(Constructor<FuncPtrStruct>())
    .define_attr("callback", &FuncPtrStruct::callback);

  Object o = c.call("new");

  // Set the callback via Ruby using a lambda
  std::string code = R"(struct = FuncPtrStruct.new
                        struct.callback = lambda { |x| x * 2 }
                        struct)";

  Data_Object<FuncPtrStruct> funcPtrStruct = m.module_eval(code);

  // Invoke the callback from C++ to verify it works
  ASSERT_NOT_EQUAL(nullptr, funcPtrStruct->callback);
  int result = funcPtrStruct->callback(5);
  ASSERT_EQUAL(10, result);
}

namespace
{
  struct Engine
  {
    int power = 5;
  };

  struct Car
  {
    static inline int count = 0;

    Car()
    {
      count++;
    }

    Car(const Car&) = delete;

    ~Car()
    {
      count--;
    }

    Engine engine;
    Engine* enginePointer = &engine;
  };
}

TESTCASE(ReturnKeepAlive)
{
  Module m = define_module("Testing");

  define_class<Engine>("Engine")
    .define_attr("power", &Engine::power);

  define_class<Car>("Car")
    .define_constructor(Constructor<Car>())
    .define_attr("engine", &Car::engine, Rice::AttrAccess::Read, Return().keepAlive())
    .define_attr("engine_pointer", &Car::enginePointer, Rice::AttrAccess::Read, Return().keepAlive());

  // Only keep references to the engines, that should stop the cars from being garbage collected
  Array engines = m.module_eval(R"(engines = 100.times.map { Car.new.engine }
                                   pointers = 100.times.map { Car.new.engine_pointer }
                                   GC.start
                                   engines + pointers)");
  ASSERT_EQUAL(200, engines.size());
  ASSERT_EQUAL(200, Car::count);
}
