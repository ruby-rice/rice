#include <functional>

#include "unittest.hpp"
#include "embed_ruby.hpp"
#include <rice/rice.hpp>

using namespace Rice;

TESTSUITE(Callback);

SETUP(Callback)
{
  embed_ruby();
}

TEARDOWN(Callback)
{
  rb_gc_start();
}

namespace
{
  using Callback_T = char*(*)(int, double, bool, char*, int&);
  Callback_T globalCallback;

  void registerCallback(Callback_T callback)
  {
    globalCallback = callback;
  }

  char* triggerCallback(int anInt, double aDouble, bool aBool, char* aString, int& intRef)
  {
    if (globalCallback)
    {
      return globalCallback(anInt, aDouble, aBool, aString, intRef);
    }
    throw std::runtime_error("Callback has not been registered");
  }
}

TESTCASE(LambdaCallBack)
{
  Module m = define_module("TestingLambda");
  m.define_module_function("register_callback", registerCallback);

  ASSERT_EQUAL(globalCallback, nullptr);

  std::string code = R"(callback = lambda do |an_int, a_double, a_bool, a_string, an_intref|
                                     values = [an_int, a_double, a_bool, a_string, an_intref]
                                     values.map {|value| value.to_s}.join(" - ")
                                   end
                        register_callback(callback))";

  m.module_eval(code);
  ASSERT((globalCallback != nullptr));

  int ref = 4;
  char hello[] = "hello";
  char* result = triggerCallback(1, 2, true, hello, ref);
  ASSERT_EQUAL("1 - 2.0 - true - hello - 4", result);
}

TESTCASE(BlockCallBack)
{
  Module m = define_module("TestingBlock");
  m.define_module_function("register_callback", registerCallback, Arg("callback")).
    define_module_function("trigger_callback", triggerCallback);

  std::string code = R"(register_callback do |an_int, a_double, a_bool, a_string, an_intref|
                          values = [an_int, a_double, a_bool, a_string, an_intref]
                          values.map {|value| value.to_s}.join(" - ")
                        end)";

  m.module_eval(code);

  String result = m.call("trigger_callback", 4, 5.5, false, "Hello block", 8);
  ASSERT_EQUAL("4 - 5.5 - false - Hello block - 8", result.c_str());
}

TESTCASE(ProcCallBack)
{
  Module m = define_module("TestingProc");
  m.define_module_function("register_callback", registerCallback).
    define_module_function("trigger_callback", triggerCallback);

  std::string code = R"(callback = Proc.new do |an_int, a_double, a_bool, a_string, an_intref|
                                      values = [an_int, a_double, a_bool, a_string, an_intref]
                                      values.map {|value| value.to_s}.join(" - ")
                                   end
                        register_callback(callback))";

  m.module_eval(code);

  int ref = 9;
  String result = m.call("trigger_callback", 8, 4.4, true, "Hello proc", ref);
  ASSERT_EQUAL("8 - 4.4 - true - Hello proc - 9", result.c_str());
}

TESTCASE(MethodCallBack)
{
  Module m = define_module("TestingMethod");
  m.define_module_function("register_callback", registerCallback).
    define_module_function("trigger_callback", triggerCallback);

  std::string code = R"(def self.callback(an_int, a_double, a_bool, a_string, an_intref)
                          values = [an_int, a_double, a_bool, a_string, an_intref]
                          values.map {|value| value.to_s}.join(" - ")
                        end
                        register_callback(method(:callback).to_proc))";

  m.module_eval(code);

  String result = m.call("trigger_callback", 11.1, 22.9, true, "Hello method", 17.2);
  ASSERT_EQUAL("11 - 22.9 - true - Hello method - 17", result.c_str());
}

namespace
{
  int functionArg(int i, int(*f)(int))
  {
    return f(i);
  }
}

TESTCASE(FunctionArg)
{
  Module m = define_module("TestingFunctionArg");
  m.define_module_function("function_arg", functionArg, Arg("i"), Arg("block"));

  std::string code = R"(function_arg(4) do |i|
                          i * i
                        end)";

  Object result = m.module_eval(code);
  ASSERT_EQUAL(16, detail::From_Ruby<int>().convert(result));
}

namespace
{
  long longArg(long value, long(*f)(long))
  {
    return f(value);
  }

  unsigned long unsignedLongArg(unsigned long value, unsigned long(*f)(unsigned long))
  {
    return f(value);
  }

  short shortArg(short value, short(*f)(short))
  {
    return f(value);
  }

  unsigned short unsignedShortArg(unsigned short value, unsigned short(*f)(unsigned short))
  {
    return f(value);
  }
}

TESTCASE(LongAndShortArgs)
{
  Module m = define_module("TestingLongAndShortArgs");
  m.define_module_function("long_arg", longArg, Arg("value"), Arg("block")).
    define_module_function("unsigned_long_arg", unsignedLongArg, Arg("value"), Arg("block")).
    define_module_function("short_arg", shortArg, Arg("value"), Arg("block")).
    define_module_function("unsigned_short_arg", unsignedShortArg, Arg("value"), Arg("block"));

  Object result = m.module_eval("long_arg(-100_000) { |i| i * 2 }");
  ASSERT_EQUAL(-200000, detail::From_Ruby<long>().convert(result));

  result = m.module_eval("unsigned_long_arg(3_000_000_000) { |i| i + 1 }");
  ASSERT_EQUAL(3000000001ul, detail::From_Ruby<unsigned long>().convert(result));

  result = m.module_eval("short_arg(-1_000) { |i| i * 2 }");
  ASSERT_EQUAL(-2000, detail::From_Ruby<short>().convert(result));

  result = m.module_eval("unsigned_short_arg(30_000) { |i| i * 2 }");
  ASSERT_EQUAL(60000, detail::From_Ruby<unsigned short>().convert(result));
}

namespace
{
  enum class CallbackColor { Red = 1, Green = 2 };
  enum class CallbackSize : unsigned char { Small = 1, Large = 200 };

  CallbackColor colorArg(CallbackColor value, CallbackColor(*f)(CallbackColor))
  {
    return f(value);
  }

  CallbackSize sizeArg(CallbackSize value, CallbackSize(*f)(CallbackSize))
  {
    return f(value);
  }
}

TESTCASE(EnumArgs)
{
  Module m = define_module("TestingEnumArgs");

  define_enum_under<CallbackColor>("Color", m).
    define_value("Red", CallbackColor::Red).
    define_value("Green", CallbackColor::Green);

  define_enum_under<CallbackSize>("Size", m).
    define_value("Small", CallbackSize::Small).
    define_value("Large", CallbackSize::Large);

  m.define_module_function("color_arg", colorArg, Arg("value"), Arg("block")).
    define_module_function("size_arg", sizeArg, Arg("value"), Arg("block"));

  Object result = m.module_eval("color_arg(Color::Red) { |color| color == Color::Red ? Color::Green : Color::Red }");
  ASSERT((CallbackColor::Green == detail::From_Ruby<CallbackColor>().convert(result)));

  result = m.module_eval("size_arg(Size::Large) { |size| size }");
  ASSERT((CallbackSize::Large == detail::From_Ruby<CallbackSize>().convert(result)));
}

#ifdef HAVE_LIBFFI
namespace
{
  struct CallbackStruct
  {
    int value = 0;
  };

  int structArg(int(*f)(CallbackStruct))
  {
    return f(CallbackStruct());
  }
}

TESTCASE(UnsupportedArg)
{
  Module m = define_module("TestingUnsupportedArg");
  define_class_under<CallbackStruct>(m, "CallbackStruct");
  m.define_module_function("struct_arg", structArg, Arg("block"));

  ASSERT_EXCEPTION_CHECK(
    Exception,
    m.module_eval("struct_arg { |value| 1 }"),
    ASSERT((std::string(ex.what()).find("Callback has a parameter or return type that is not supported by libffi") == 0))
  );
}
#endif

namespace
{
  using Callback_T2 = char*(*)();
  std::vector<Callback_T2> callbacks;

  void registerTwoCallbacks(Callback_T2 callback1, Callback_T2 callback2)
  {
    callbacks.push_back(callback1);
    callbacks.push_back(callback2);
  }

  char* triggerCallback(int callBackIndex)
  {
    Callback_T2 callback = callbacks[callBackIndex];
    char* result = callback();
    return result;
  }
}

#ifdef HAVE_LIBFFI
TESTCASE(MultipleCallbacks)
{
  Module m = define_module("TestingMultipleCallbacks");
  m.define_module_function<void(*)(Callback_T2, Callback_T2)>("register_callback", registerTwoCallbacks).
    define_module_function<char*(*)(int)>("trigger_callback", triggerCallback, Return().takeOwnership());

  // The callback returns char* which we need to take ownership of otherwise it will be freed
  // when the Ruby string from the proc gets GCed.
  define_callback<Callback_T2>(Return().takeOwnership());

  std::string code = R"(proc1 = Proc.new do
                                  "Proc 1"
                                end

                        proc2 = Proc.new do
                                  "Proc 2"
                                end

                        register_callback(proc1, proc2))";

  m.module_eval(code);

  String result = m.call("trigger_callback", 0);
  ASSERT_EQUAL("Proc 1", result.c_str());

  result = m.call("trigger_callback", 1);
  ASSERT_EQUAL("Proc 2", result.c_str());
}
#endif

namespace
{
  using Callback_T3 = char*(*)(void* userData);
  Callback_T3 globalCallback3;
  void* globalUserData = nullptr;

  void registerCallback3(Callback_T3 callback, void* userData)
  {
    globalCallback3 = callback;
    globalUserData = userData;
  }

  char* triggerCallback3()
  {
    if (globalCallback3)
    {
      return globalCallback3(globalUserData);
    }
    throw std::runtime_error("Callback has not been registered");
  }
}

TESTCASE(UserData)
{
  Module m = define_module("TestingUserData");
  m.define_module_function("register_callback", registerCallback3, Arg("callback"), Arg("user_data").setOpaque()).
    define_module_function("trigger_callback", triggerCallback3);

  define_callback<Callback_T3>(Arg("user_data").setOpaque());

  std::string code = R"(class UserDataClass
                        end

                        user_data_1 = UserDataClass.new

                        callback = Proc.new do |user_data_2|
                                     unless user_data_1.equal?(user_data_2)
                                       raise("Unexpected user data object")
                                     end
                                     user_data_2.class.name
                                   end

                        register_callback(callback, user_data_1))";

  m.module_eval(code);

  String result = m.call("trigger_callback");
  ASSERT_EQUAL("TestingUserData::UserDataClass", result.c_str());
}

namespace
{
  using Callback_T4 = void(*)(void* userData);
  Callback_T4 globalCallback4;
  void* globalUserData4 = nullptr;

  void registerCallback4(Callback_T4 callback, void* userData)
  {
    globalCallback4 = callback;
    globalUserData4 = userData;
  }

  void triggerCallback4()
  {
    if (globalCallback4)
    {
      globalCallback4(globalUserData4);
    }
    else
    {
      throw std::runtime_error("Callback has not been registered");
    }
  }
}

TESTCASE(VoidReturn)
{
  Module m = define_module("TestingUserData");
  m.define_module_function("register_callback4", registerCallback4, Arg("callback"), Arg("user_data").setOpaque()).
    define_module_function("trigger_callback4", triggerCallback4);

  define_callback<Callback_T4>(Arg("user_data").setOpaque());

  std::string code = R"(class UserDataClass
                        end

                        user_data_1 = UserDataClass.new

                        callback = Proc.new do |user_data_2|
                                     unless user_data_1.equal?(user_data_2)
                                       raise("Unexpected user data object")
                                     end
                                     user_data_2.class.name
                                   end

                        register_callback4(callback, user_data_1))";

  m.module_eval(code);

  Object result = m.call("trigger_callback4");
  ASSERT(result.is_nil());
}

namespace
{
  using NullableCallback_T = int(*)(int);

  bool isNullCallback(NullableCallback_T callback)
  {
    return callback == nullptr;
  }

  NullableCallback_T getNullCallback()
  {
    return nullptr;
  }
}

TESTCASE(NullCallbacks)
{
  Module m = define_module("TestingNullCallback");
  m.define_module_function("null_callback?", isNullCallback).
    define_module_function("get_null_callback", getNullCallback);

  Array result = m.module_eval("[null_callback?(nil), null_callback?(proc { |i| i }), get_null_callback]");
  ASSERT_EQUAL("[true, false, nil]", result.inspect().c_str());
}
