#include "unittest.hpp"
#include "embed_ruby.hpp"

#include <rice/rice.hpp>

using namespace Rice;

TESTSUITE(Instance_Registry);

namespace
{
  class MyClass
  {
  public:
    int flag()
    {
      return flag_;
    }

  private:
    int flag_ = 123;
  };

  class Factory
  {
  public:
    static void reset()
    {
      delete Factory::instance_;
      Factory::instance_ = nullptr;
    }

  public:
    Factory* factory()
    {
      return this;
    }

    MyClass* transferPointer()
    {
      return new MyClass();
    }

    MyClass* keepPointer()
    {
      return this->instance();
    }

    MyClass& keepReference()
    {
      return *this->instance();
    }

    MyClass value()
    {
      return MyClass();
    }

    MyClass moveValue()
    {
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpessimizing-move"
      return std::move(MyClass());
#pragma GCC diagnostic pop
    }

    MyClass* instance()
    {
      if (!instance_)
      {
        instance_ = new MyClass();
      }
      return instance_;
    }

  public:
    static inline MyClass* instance_ = nullptr;
  };
}

SETUP(Instance_Registry)
{
  embed_ruby();

  define_class<MyClass>("MyClass")
    .define_method("flag", &MyClass::flag);

  define_class<Factory>("Factory").
    define_constructor(Constructor<Factory>()).
    define_singleton_function("reset", &Factory::reset).
    define_method("factory", &Factory::factory).
    define_method("value", &Factory::value).
    define_method("move_value", &Factory::moveValue).
    define_method("transfer_pointer", &Factory::transferPointer, Return().takeOwnership()).
    define_method("keep_pointer", &Factory::keepPointer).
    define_method("copy_reference", &Factory::keepReference, Return().takeOwnership()).
    define_method("keep_reference", &Factory::keepReference);
}

TEARDOWN(Instance_Registry)
{
  detail::Registries::instance.instances.mode = detail::InstanceRegistry::Mode::Owned;
  Data_Type<MyClass>::unbind();
  Data_Type<Factory>::unbind();
  rb_gc_start();
}

TESTCASE(TransferPointer)
{
  detail::Registries::instance.instances.mode = detail::InstanceRegistry::Mode::Owned;
  Factory::reset();

  Module m = define_module("TestingModule");
  Object factory = m.module_eval("Factory.new");

  Data_Object<MyClass> my_class1 = factory.call("transfer_pointer");
  Data_Object<MyClass> my_class2 = factory.call("transfer_pointer");

  ASSERT(!my_class1.is_equal(my_class2));
  ASSERT_NOT_EQUAL(my_class1.get(), my_class2.get());
}

TESTCASE(KeepPointerOwnedMode)
{
  detail::Registries::instance.instances.mode = detail::InstanceRegistry::Mode::Owned;
  Factory::reset();

  Module m = define_module("TestingModule");

  Object factory = m.module_eval("Factory.new");

  Data_Object<MyClass> my_class1 = factory.call("keep_pointer");
  Data_Object<MyClass> my_class2 = factory.call("keep_pointer");

  ASSERT(!my_class1.is_equal(my_class2));
  ASSERT_EQUAL(my_class1.get(), my_class2.get());
}

TESTCASE(KeepPointerAllMode)
{
  detail::Registries::instance.instances.mode = detail::InstanceRegistry::Mode::All;
  Factory::reset();

  Module m = define_module("TestingModule");

  Object factory = m.module_eval("Factory.new");

  Data_Object<MyClass> my_class1 = factory.call("keep_pointer");
  Data_Object<MyClass> my_class2 = factory.call("keep_pointer");

  ASSERT(my_class1.is_equal(my_class2));
  ASSERT_EQUAL(my_class1.get(), my_class2.get());
}

TESTCASE(KeepPointerWithoutTracking)
{
  detail::Registries::instance.instances.mode = detail::InstanceRegistry::Mode::Off;
  Factory::reset();

  Module m = define_module("TestingModule");

  Object factory = m.module_eval("Factory.new");

  Data_Object<MyClass> my_class1 = factory.call("keep_pointer");
  Data_Object<MyClass> my_class2 = factory.call("keep_pointer");

  ASSERT(!my_class1.is_equal(my_class2));
  ASSERT_EQUAL(my_class1.get(), my_class2.get());
}

TESTCASE(KeepReferenceOwnedMode)
{
  detail::Registries::instance.instances.mode = detail::InstanceRegistry::Mode::Owned;
  Factory::reset();

  Module m = define_module("TestingModule");

  Object factory = m.module_eval("Factory.new");

  Data_Object<MyClass> my_class1 = factory.call("keep_reference");
  Data_Object<MyClass> my_class2 = factory.call("keep_reference");

  ASSERT(!my_class1.is_equal(my_class2));
  ASSERT_EQUAL(my_class1.get(), my_class2.get());
}

TESTCASE(KeepReferenceAllMode)
{
  detail::Registries::instance.instances.mode = detail::InstanceRegistry::Mode::All;
  Factory::reset();

  Module m = define_module("TestingModule");

  Object factory = m.module_eval("Factory.new");

  Data_Object<MyClass> my_class1 = factory.call("keep_reference");
  Data_Object<MyClass> my_class2 = factory.call("keep_reference");

  ASSERT(my_class1.is_equal(my_class2));
  ASSERT_EQUAL(my_class1.get(), my_class2.get());
}

TESTCASE(KeepReferenceWithoutTracking)
{
  detail::Registries::instance.instances.mode = detail::InstanceRegistry::Mode::Off;
  Factory::reset();

  Module m = define_module("TestingModule");

  Object factory = m.module_eval("Factory.new");

  Data_Object<MyClass> my_class1 = factory.call("keep_reference");
  Data_Object<MyClass> my_class2 = factory.call("keep_reference");

  ASSERT(!my_class1.is_equal(my_class2));
  ASSERT_EQUAL(my_class1.get(), my_class2.get());
}

TESTCASE(CopyReference)
{
  detail::Registries::instance.instances.mode = detail::InstanceRegistry::Mode::Owned;
  Factory::reset();

  Module m = define_module("TestingModule");
  Object factory = m.module_eval("Factory.new");

  Data_Object<MyClass> my_class1 = factory.call("copy_reference");
  Data_Object<MyClass> my_class2 = factory.call("copy_reference");

  ASSERT(!my_class1.is_equal(my_class2));
  ASSERT_NOT_EQUAL(my_class1.get(), my_class2.get());
}

TESTCASE(TransferValue)
{
  detail::Registries::instance.instances.mode = detail::InstanceRegistry::Mode::Owned;
  Factory::reset();

  Module m = define_module("TestingModule");
  Object factory = m.module_eval("Factory.new");

  Data_Object<MyClass> my_class1 = factory.call("value");
  Data_Object<MyClass> my_class2 = factory.call("value");

  ASSERT(!my_class1.is_equal(my_class2));
  ASSERT_NOT_EQUAL(my_class1.get(), my_class2.get());
}

TESTCASE(MoveValue)
{
  detail::Registries::instance.instances.mode = detail::InstanceRegistry::Mode::Owned;
  Factory::reset();

  Module m = define_module("TestingModule");
  Object factory = m.module_eval("Factory.new");

  Data_Object<MyClass> my_class1 = factory.call("move_value");
  Data_Object<MyClass> my_class2 = factory.call("move_value");

  ASSERT(!my_class1.is_equal(my_class2));
  ASSERT_NOT_EQUAL(my_class1.get(), my_class2.get());
}

TESTCASE(RubyObjectGced)
{
  detail::Registries::instance.instances.mode = detail::InstanceRegistry::Mode::All;
  Factory::reset();

  Module m = define_module("TestingModule");
  Object factory = m.module_eval("Factory.new");

  {
    // Track the C++ object returned by keepPointer
    Data_Object<MyClass> my_class1 = factory.call("keep_pointer");
    rb_gc_start();
  }

  // Make my_class1 invalid
  rb_gc_start();

  // Get the object again - this should *not* return the previous value
  Data_Object<MyClass> my_class2 = factory.call("keep_pointer");

  // Call a method on the ruby object
  String className = my_class2.class_name();
  ASSERT_EQUAL(std::string("MyClass"), className.str());
}

// Disabled: This test demonstrates that Ruby has no control over C++ managed
// object lifetimes. After Factory.reset deletes the C++ object, obj.flag reads
// freed memory. The result is undefined behavior — there is no portable way to
// assert on the value, so the test is unreliable across platforms.
/*
TESTCASE(AllMode_CppFreeUnderRubyWrapper_CrashRepro)
{
  Factory::reset();

  Module m = define_module("TestingModule");
  std::string code = R"(factory = Factory.new
                        obj = factory.keep_pointer
                        # Simulate C++ freeing the object out from under Ruby by resetting the Factory, which deletes the MyClass instance.
                        Factory.reset
                        obj.flag)";

  // C++ frees the object out from under Ruby while Ruby still holds a wrapper.
  detail::Registries::instance.instances.mode = detail::InstanceRegistry::Mode::All;
  Object result = m.module_eval(code);
  ASSERT_NOT_EQUAL(123, detail::From_Ruby<int>().convert(result.value()));
}
*/

namespace
{
  struct Wheel
  {
    int size = 1;
  };

  struct Vehicle
  {
    Wheel wheel;
  };

  struct Truck : Vehicle
  {
  };

  Vehicle* toVehicle(Truck* truck)
  {
    return truck;
  }
}

TESTCASE(SameAddress)
{
  detail::Registries::instance.instances.mode = detail::InstanceRegistry::Mode::All;

  define_class<Wheel>("Wheel");
  define_class<Vehicle>("Vehicle")
    .define_constructor(Constructor<Vehicle>())
    .define_attr("wheel", &Vehicle::wheel, Rice::AttrAccess::Read);

  // A vehicle and its first member, wheel, have the same address
  Module m = define_module("TestingModule");
  std::string code = R"(
    vehicle = Vehicle.new
    wheel = vehicle.wheel
    [wheel.class, wheel.equal?(vehicle.wheel)]
  )";
  Array result = m.module_eval(code);
  ASSERT_EQUAL("[Wheel, true]", result.inspect().str());
}

TESTCASE(BaseClass)
{
  detail::Registries::instance.instances.mode = detail::InstanceRegistry::Mode::All;

  define_class<Vehicle>("Vehicle");
  define_class<Truck, Vehicle>("Truck")
    .define_constructor(Constructor<Truck>());

  // Returning a pointer to a base class finds the Ruby object for the derived class
  Module m = define_module("TestingModule");
  m.define_module_function("to_vehicle", &toVehicle);
  std::string code = R"(
    truck = Truck.new
    TestingModule.to_vehicle(truck).equal?(truck)
  )";
  Object result = m.module_eval(code);
  ASSERT_EQUAL(Qtrue, result.value());
}

namespace
{
  // Ruby is told that it owns this object, but does not delete it, so that the test does not
  // crash if there is more than one owner
  struct Shared
  {
    static void operator delete(void*)
    {
    }

    Wheel wheel;
  };

  Shared shared;

  Shared* takeShared()
  {
    return &shared;
  }

  Shared* borrowShared()
  {
    return &shared;
  }
}

TESTCASE(OwnerStaysRegistered)
{
  detail::Registries::instance.instances.mode = detail::InstanceRegistry::Mode::Owned;

  define_class<Wheel>("Wheel");
  define_class<Shared>("Shared")
    .define_attr("wheel", &Shared::wheel, Rice::AttrAccess::Read);

  Module m = define_module("TestingModule");
  m.define_module_function("take_shared", &takeShared, Return().takeOwnership());
  m.define_module_function("borrow_shared", &borrowShared);

  // Garbage collecting Ruby objects that borrow a C++ object does not affect its owner
  std::string code = R"(
    owner = TestingModule.take_shared
    1000.times { TestingModule.borrow_shared.wheel }
    GC.start
    TestingModule.take_shared.equal?(owner)
  )";
  Object result = m.module_eval(code);
  ASSERT_EQUAL(Qtrue, result.value());
}

namespace
{
  class Slot
  {
  public:
    Slot(int value) : value_(value)
    {
    }

    int value() { return this->value_; }

    // Always use the same address, like a memory allocator that reuses freed memory
    static void* operator new(size_t) { return Slot::memory_; }
    static void operator delete(void*) { }

  private:
    alignas(int) static inline char memory_[sizeof(int)];
    int value_;
  };
}

TESTCASE(AddressReusedAfterTransferToCpp)
{
  detail::Registries::instance.instances.mode = detail::InstanceRegistry::Mode::Owned;

  define_class<Slot>("Slot")
    .define_method("value", &Slot::value);

  Module m = define_module("TestingModule");
  m.define_module_function("create_slot", [](int value) -> Slot* { return new Slot(value); }, Return().takeOwnership());
  m.define_module_function("destroy_slot", [](Slot* slot) { delete slot; }, Arg("slot").takeOwnership());

  std::string code = R"(
    first = TestingModule.create_slot(1)
    TestingModule.destroy_slot(first)
    second = TestingModule.create_slot(2)
    [second.equal?(first), second.value]
  )";
  Array result = m.module_eval(code);
  ASSERT_EQUAL("[false, 2]", result.inspect().c_str());
}
