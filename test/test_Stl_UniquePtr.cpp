#include "unittest.hpp"
#include "embed_ruby.hpp"
#include <rice/rice.hpp>
#include <rice/stl.hpp>

#include <memory>

using namespace Rice;

TESTSUITE(UniquePtr);

namespace
{
  class ConstTarget;

  class MyClass
  {
  public:
    static inline int32_t constructorCalls = 0;
    static inline int32_t copyConstructorCalls = 0;
    static inline int32_t moveConstructorCalls = 0;
    static inline int32_t destructorCalls = 0;

    static void reset()
    {
      constructorCalls = 0;
      copyConstructorCalls = 0;
      moveConstructorCalls = 0;
      destructorCalls = 0;
    }

  public:
    int flag = 0;

  public:
    MyClass()
    {
      constructorCalls++;
    }

    ~MyClass()
    {
      destructorCalls++;
    }

    MyClass(const MyClass& other): flag(other.flag)
    {
      copyConstructorCalls++;
    }

    MyClass(MyClass&& other) : flag(other.flag)
    {
      moveConstructorCalls++;
    }

    void setFlag(int value)
    {
      this->flag = value;
    }

    int getFlag()
    {
      return this->flag;
    }
  };

  class Factory
  {
  public:
    std::unique_ptr<MyClass> transfer()
    {
      return std::make_unique<MyClass>();
    }
  };

  class Sink
  {
  public:
    int takeOwnership(std::unique_ptr<MyClass> ptr)
    {
      return ptr->flag;
    }

    int updatePointer(std::unique_ptr<MyClass>& ptr, MyClass* myClass)
    {
      ptr.reset(myClass);
      return ptr->flag;
    }
  };

  int extractFlagUniquePtrRef(std::unique_ptr<MyClass>& myClass)
  {
    return myClass->flag;
  }
}

SETUP(UniquePtr)
{
  embed_ruby();

#if RUBY_API_VERSION_MAJOR == 3 && RUBY_API_VERSION_MINOR >= 2
  rb_eval_string("GC.stress = true");
#endif

  define_class<MyClass>("MyClass").
    define_constructor(Constructor<MyClass>()).
    define_method("set_flag", &MyClass::setFlag).
    define_method("get_flag", &MyClass::getFlag);

  define_class<Factory>("Factory").
    define_constructor(Constructor<Factory>()).
    define_method("transfer", &Factory::transfer);

  define_class<Sink>("Sink").
    define_constructor(Constructor<Sink>()).
    define_method("take_ownership", &Sink::takeOwnership).
    define_method("update_pointer", &Sink::updatePointer,
      Arg("ptr"), Arg("myClass").takeOwnership());

  define_global_function("extract_flag_unique_ptr_ref", &extractFlagUniquePtrRef);
}

TEARDOWN(UniquePtr)
{
  Data_Type<MyClass>::unbind();
  Data_Type<Factory>::unbind();
  Data_Type<Sink>::unbind();
  Data_Type<ConstTarget>::unbind();
  rb_gc_start();
#if RUBY_API_VERSION_MAJOR == 3 && RUBY_API_VERSION_MINOR >= 2
  rb_eval_string("GC.stress = false");
#endif
}

TESTCASE(takeOwnership)
{
  MyClass::reset();

  Module m = define_module("TestingModule");

  std::string code = R"(factory = Factory.new
                        10.times do |i|
                          my_class = factory.transfer
                          my_class.set_flag(i)
                          my_class = nil
                        end)";

  m.module_eval(code);
  rb_gc_start();

  ASSERT_EQUAL(10, MyClass::constructorCalls);
  ASSERT_EQUAL(0, MyClass::copyConstructorCalls);
  ASSERT_EQUAL(0, MyClass::moveConstructorCalls);
  ASSERT_EQUAL(10, MyClass::destructorCalls);
}

TESTCASE(RefParameter)
{
  MyClass::reset();

  Module m = define_module("TestingModule");

  std::string code = R"(factory = Factory.new
                        my_class = factory.transfer
                        my_class.set_flag(7)
                        extract_flag_unique_ptr_ref(my_class))";

  Object result = m.module_eval(code);
  ASSERT_EQUAL(7, detail::From_Ruby<int>().convert(result));
}

TESTCASE(RoundTrip)
{
  MyClass::reset();

  Module m = define_module("TestingModule");

  // Create ruby objects that point to the same instance of MyClass
  std::string code = R"(factory = Factory.new
                        my_class = factory.transfer
                        my_class.set_flag(5)
                        
                        sink = Sink.new
                        sink.take_ownership(my_class))";

  Object result = m.instance_eval(code);
  ASSERT_EQUAL(5, detail::From_Ruby<int>().convert(result.value()));

  ASSERT_EQUAL(1, MyClass::constructorCalls);
  ASSERT_EQUAL(0, MyClass::copyConstructorCalls);
  ASSERT_EQUAL(0, MyClass::moveConstructorCalls);
  ASSERT_EQUAL(1, MyClass::destructorCalls);
}

TESTCASE(Update)
{
  MyClass::reset();

  Module m = define_module("TestingModule");

  // Create ruby objects that point to the same instance of MyClass
  std::string code = R"(factory = Factory.new
                        my_class1 = factory.transfer
                        my_class1.set_flag(5)
                        
                        my_class2 = MyClass.new
                        my_class2.set_flag(11)

                        sink = Sink.new
                        sink.update_pointer(my_class1, my_class2))";

  Object result = m.instance_eval(code);
  ASSERT_EQUAL(11, detail::From_Ruby<long>().convert(result.value()));
}

TESTCASE(Klass)
{
  define_unique_ptr<MyClass>();
  detail::TypeDetail<std::unique_ptr<MyClass>> typeDetail;
  Module aModule("Std");
  Object expected = aModule.const_get("UniquePtr≺AnonymousNamespace꞉꞉MyClass≻");
  VALUE actual = typeDetail.rubyKlass();
  ASSERT_EQUAL(expected.value(), actual);
}

TESTCASE(Empty)
{
  Module m = define_module("TestingModule");

  std::string code = R"(factory = Factory.new
                        unique_ptr = factory.transfer
                        unique_ptr.empty?)";

  Object result = m.module_eval(code);
  ASSERT_EQUAL(Qfalse, result.value());
}

TESTCASE(Release)
{
  MyClass::reset();

  Module m = define_module("TestingModule");

  std::string code = R"(factory = Factory.new
                        $unique_ptr = factory.transfer
                        $unique_ptr.release)";

  Object result = m.module_eval(code);
  ASSERT_EQUAL("MyClass", result.class_name().str());

  code = R"($unique_ptr.empty?)";
  result = m.module_eval(code);
  ASSERT_EQUAL(Qtrue, result.value());

  code = R"($unique_ptr.set_flag(8))";

  ASSERT_EXCEPTION_CHECK(
    Exception,
    m.module_eval(code),
    ASSERT(std::string(ex.what()).find("undefined method") == 0));
}

TESTCASE(ManagedObject)
{
  Module m = define_module("UniquePtrManagedObject");
  m.define_module_function("flag_pointer", [](MyClass* myClass)
    {
      return myClass->flag;
    }).
    define_module_function("flag_reference", [](MyClass& myClass)
    {
      return myClass.flag;
    });

  std::string code = R"(pointer = Factory.new.transfer
                        pointer.set_flag(6)
                        [flag_pointer(pointer), flag_reference(pointer), pointer.empty?])";
  Array result = m.instance_eval(code);
  ASSERT_EQUAL("[6, 6, false]", result.inspect().str());
}

TESTCASE(Reset)
{
  MyClass::reset();
  Module m = define_module("UniquePtrReset");

  std::string code = R"(pointer = Factory.new.transfer
                        object = MyClass.new
                        object.set_flag(12)
                        pointer.reset(object)
                        pointer.get_flag)";
  Object result = m.instance_eval(code);
  ASSERT_EQUAL(12, detail::From_Ruby<int>().convert(result));

  // The unique_ptr now owns the object, so Ruby must not free it too
  rb_gc_start();
  ASSERT(MyClass::destructorCalls <= MyClass::constructorCalls);
}

TESTCASE(ResetSmartPointer)
{
  Module m = define_module("UniquePtrResetSmartPointer");

  // The object would be freed twice if two smart pointers managed it
  std::string code = R"(Factory.new.transfer.reset(Factory.new.transfer))";
  ASSERT_EXCEPTION_CHECK(
    Exception,
    m.instance_eval(code),
    ASSERT_EQUAL(rb_eTypeError, ex.class_of()));
}

// --- unique_ptr<const T> tests ---
// When unique_ptr wraps a const T, the Wrapper::get() method must handle
// the const-to-void* conversion. Without a cast, data_.get() returns
// const T* which cannot implicitly convert to void*.
namespace
{
  class ConstTarget
  {
  public:
    int value;

    ConstTarget() : value(0) {}
    ConstTarget(int v) : value(v) {}

    int getValue() const { return value; }
  };

  std::unique_ptr<const ConstTarget> createConstTarget(int v)
  {
    return std::make_unique<const ConstTarget>(v);
  }

  int extractConstTargetValue(const std::unique_ptr<const ConstTarget>& ptr)
  {
    return ptr->getValue();
  }
}

TESTCASE(UniquePtrConstT)
{
  define_class<ConstTarget>("ConstTarget").
    define_constructor(Constructor<ConstTarget, int>(),
      Arg("v")).
    define_method("get_value", &ConstTarget::getValue);

  Module m = define_module("UniquePtrConstTest").
    define_module_function("create_const_target", &createConstTarget).
    define_module_function("extract_const_target_value", &extractConstTargetValue);

  // Test that unique_ptr<const T> can be unwrapped to access the inner T
  std::string code = R"(ptr = create_const_target(42)
                        extract_const_target_value(ptr))";

  Object result = m.instance_eval(code);
  ASSERT_EQUAL(42, detail::From_Ruby<int>().convert(result.value()));
}

namespace
{
  std::unique_ptr<MyClass> emptyPointer()
  {
    return std::unique_ptr<MyClass>();
  }
}

TESTCASE(RespondTo)
{
  Module m = define_module("UniquePtrRespondTo");

  // Check methods defined on the pointer, on the object it holds, and on neither
  std::string code = R"(pointer = Factory.new.transfer
                        [:get, :set_flag, :no_such_method].map { |name| pointer.respond_to?(name) })";
  Array result = m.module_eval(code);
  ASSERT_EQUAL("[true, true, false]", result.inspect().str());
}

TESTCASE(RespondToMethod)
{
  Module m = define_module("UniquePtrRespondTo");

  std::string code = R"(pointer = Factory.new.transfer
                        pointer.method(:set_flag).call(5)
                        pointer.get.respond_to?(:set_flag))";
  Object result = m.module_eval(code);
  ASSERT_EQUAL(Qtrue, result.value());
}

TESTCASE(RespondToEmpty)
{
  Module m = define_module("UniquePtrRespondTo");
  m.define_module_function("empty_pointer", &emptyPointer);

  Array result = m.module_eval("[:get, :set_flag].map { |name| empty_pointer.respond_to?(name) }");
  ASSERT_EQUAL("[true, false]", result.inspect().str());
}

TESTCASE(ReleasedPointerParameter)
{
  Module m = define_module("UniquePtrReleasedPointerParameter");
  m.define_module_function("reference", [](MyClass& myClass)
    {
      return myClass.flag;
    });

  // The pointer is empty after it is released
  std::string code = R"(pointer = Factory.new.transfer
                        pointer.release
                        reference(pointer))";
  ASSERT_EXCEPTION_CHECK(
    Exception,
    m.instance_eval(code),
    ASSERT_EQUAL(rb_eArgError, ex.class_of()));
}
