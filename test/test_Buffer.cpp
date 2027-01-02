#include "unittest.hpp"
#include "embed_ruby.hpp"
#include <rice/rice.hpp>

#include <limits>
#include <cmath>

using namespace Rice;

TESTSUITE(Buffer);

SETUP(Buffer)
{
  embed_ruby();
}

TEARDOWN(Buffer)
{
  rb_gc_start();
}

TESTCASE(Char)
{
  define_buffer<char>();

  Module m = define_module("BufferTesting");

  std::string code = R"(Rice::Buffer≺char≻.new("my string"))";
  Object result = m.instance_eval(code);

  ASSERT_EQUAL("Rice::Buffer≺char≻", result.class_name().c_str());
  ASSERT_EQUAL("my string", String(result.call("bytes")).c_str());

  Array array = result.call("to_ary");
  ASSERT_EQUAL("109, 121, 32, 115, 116, 114, 105, 110, 103", array.join(", ").c_str());

  Object size = result.call("size");
  ASSERT_EQUAL(9, detail::From_Ruby<int>().convert(size));

  Data_Object<Buffer<char>> dataObject(result);
  Buffer<char> buffer = std::move(*dataObject);
  ASSERT_EQUAL("my string", buffer.ptr());
  ASSERT_EQUAL(9, (int)buffer.size());
}

TESTCASE(CharMethods)
{
  define_buffer<char>();
  std::vector<detail::Native*> natives = detail::Registries::instance.natives.lookup(Data_Type<Buffer<char>>::klass());
  ASSERT_EQUAL((size_t)12, natives.size());

  define_buffer<char>();
  natives = detail::Registries::instance.natives.lookup(Data_Type<Buffer<char>>::klass());
  ASSERT_EQUAL((size_t)12, natives.size());
}

TESTCASE(CharPointerMethods)
{
  define_buffer<char*>();
  std::vector<detail::Native*> natives = detail::Registries::instance.natives.lookup(Data_Type<Buffer<char*>>::klass());
  ASSERT_EQUAL((size_t)12, natives.size());

  define_buffer<char*>();
  natives = detail::Registries::instance.natives.lookup(Data_Type<Buffer<char*>>::klass());
  ASSERT_EQUAL((size_t)12, natives.size());
}

TESTCASE(CharArray)
{
  define_buffer<char>();

  Module m = define_module("BufferTesting");

  std::string code = R"(Rice::Buffer≺char≻.new([0, 127, 128, 255, 256, -128, -129, -255]))";
  Data_Object<Buffer<char>> result = m.instance_eval(code);
  Buffer<char> buffer = std::move(*result);
  char* data = buffer.ptr();

  ASSERT_EQUAL(data[0], 0);
  ASSERT_EQUAL(data[1], 127);
  ASSERT_EQUAL(data[2], -128);
  ASSERT_EQUAL(data[3], -1);
  ASSERT_EQUAL(data[4], 0);
  ASSERT_EQUAL(data[5], -128);
  ASSERT_EQUAL(data[6], 127);
  ASSERT_EQUAL(data[7], 1);
}

TESTCASE(ConstChar)
{
  define_buffer<const char>();

  Module m = define_module("BufferTesting");

  std::string code = R"(Rice::Buffer≺char const≻.new("my string"))";
  Object object = m.instance_eval(code);
  ASSERT_EQUAL("Rice::Buffer≺char const≻", object.class_name().c_str());

  String bytes = object.call("bytes");
  ASSERT_EQUAL(std::string("my string"), bytes.str());

  Array array = object.call("to_ary");
  ASSERT_EQUAL("109, 121, 32, 115, 116, 114, 105, 110, 103", array.join(", ").c_str());

  Object size = object.call("size");
  ASSERT_EQUAL(9, detail::From_Ruby<int>().convert(size));

  Data_Object<Buffer<const char>> dataObject(object);
  Buffer<const char> buffer = std::move(*dataObject);
  ASSERT_EQUAL(std::string("my string"), std::string(buffer.ptr(), buffer.size()));
  ASSERT_EQUAL(9, (int)buffer.size());
}

TESTCASE(signed_char_pointer)
{
  define_buffer<signed char>();
  Module m = define_module("Testing");

  std::string code = R"(Rice::Buffer≺signed char≻.new("my string"))";
  Data_Object<Buffer<signed char>> result = m.instance_eval(code);
  Buffer<signed char> buffer = std::move(*result);
  signed char* data = buffer.ptr();

  signed char* expected = (signed char*)"my string";
  ASSERT_EQUAL(*expected, *data);

  code = R"(Rice::Buffer≺signed char≻.new([0, 127, 128, 255, 256, -128, -129, -255]))";
  result = m.instance_eval(code);
  buffer = std::move(*result);
  data = buffer.ptr();

  ASSERT_EQUAL(data[0], 0);
  ASSERT_EQUAL(data[1], 127);
  ASSERT_EQUAL(data[2], -128);
  ASSERT_EQUAL(data[3], -1);
  ASSERT_EQUAL(data[4], 0);
  ASSERT_EQUAL(data[5], -128);
  ASSERT_EQUAL(data[6], 127);
  ASSERT_EQUAL(data[7], 1);
}

TESTCASE(char_pointer_const)
{
  define_buffer<char>();
  Module m = define_module("Testing");

  std::string code = R"(Rice::Buffer≺char≻.new("my string"))";

  Data_Object<Buffer<char>> result = m.instance_eval(code);
  Buffer<char> buffer = std::move(*result);
  char* data = buffer.ptr();

  const char* expected = "my string";
  ASSERT_EQUAL(expected, data);

  code = R"(Rice::Buffer≺char≻.new(""))";
  result = m.instance_eval(code);
  buffer = std::move(*result);
  data = buffer.ptr();

  expected = "";
  ASSERT_EQUAL(expected, data);
}

TESTCASE(unsigned_char_pointer)
{
  define_buffer<unsigned char>();
  Module m = define_module("Testing");

  std::string code = R"(Rice::Buffer≺unsigned char≻.new([0, 127, 128, 255, 256, -128, -129, -255]))";
  Data_Object<Buffer<unsigned char>> result = m.instance_eval(code);
  Buffer<unsigned char> buffer = std::move(*result);
  unsigned char* data = buffer.ptr();

  ASSERT_EQUAL(data[0], 0x0);
  ASSERT_EQUAL(data[1], 0x7F);
  ASSERT_EQUAL(data[2], 0x80);
  ASSERT_EQUAL(data[3], 0xFF);
  ASSERT_EQUAL(data[4], 0x00);
  ASSERT_EQUAL(data[5], 0x80);
  ASSERT_EQUAL(data[6], 0x7F);
  ASSERT_EQUAL(data[7], 0x01);

  code = R"(array = [0, 127, 128, 255, 256, -128, -129, -255]
              packed = array.pack("C*")
              Rice::Buffer≺unsigned char≻.new(packed))";
  result = m.instance_eval(code);
  buffer = std::move(*result);
  data = buffer.ptr();

  ASSERT_EQUAL(data[0], 0x0);
  ASSERT_EQUAL(data[1], 0x7F);
  ASSERT_EQUAL(data[2], 0x80);
  ASSERT_EQUAL(data[3], 0xFF);
  ASSERT_EQUAL(data[4], 0x00);
  ASSERT_EQUAL(data[5], 0x80);
  ASSERT_EQUAL(data[6], 0x7F);
  ASSERT_EQUAL(data[7], 0x01);
}

TESTCASE(float_array_array)
{
  define_buffer<float*>();
  Module m = define_module("Testing");

  std::string code = R"(Rice::Buffer≺float∗≻.new([[1.1, 2.2], [3.3, 4.4], [5.5, 6.6]]))";
  Data_Object<Buffer<float*>> result = m.instance_eval(code);
  Buffer<float*> buffer = std::move(*result);

  ASSERT_EQUAL(3, (int)buffer.size());

  float* values = buffer[0];
  ASSERT_IN_DELTA(1.1, values[0], 0.1);
  ASSERT_IN_DELTA(2.2, values[1], 0.1);

  values = buffer[1];
  ASSERT_IN_DELTA(3.3, values[0], 0.1);
  ASSERT_IN_DELTA(4.4, values[1], 0.1);

  values = buffer[2];
  ASSERT_IN_DELTA(5.5, values[0], 0.1);
  ASSERT_IN_DELTA(6.6, values[1], 0.1);
}

TESTCASE(wrong_type)
{
  define_buffer<float*>();
  Module m = define_module("Testing");

  std::string code = R"(Rice::Buffer≺float∗≻.new([[4, "bad"], [2, 1]]))";

  ASSERT_EXCEPTION_CHECK(
    Exception,
    m.module_eval(code),
    ASSERT_EQUAL("can't convert String into Float", ex.what())
  );
}

namespace
{
  static double Speeds[] = { 44.0, 55.0, 66.0 };
  static double* SpeedsPtr[] = { new double(44.0), new double(55.0), new double(66.0) };

  double* speeds()
  {
    return Speeds;
  }

  double** speedsPtr()
  {
    return SpeedsPtr;
  }
}

TESTCASE(pointer_of_doubles)
{
  Module m = define_module("Testing").
    define_module_function("speeds", &speeds, ReturnBuffer()).
    define_module_function("speeds_ptr", &speedsPtr, ReturnBuffer());

  std::string code = R"(buffer = Rice::Buffer≺double≻.new(speeds, 3)
                        buffer[2])";

  Object result = m.module_eval(code);
  ASSERT_EQUAL(66.0, detail::From_Ruby<double>().convert(result));

  code = R"(buffer_outer = Rice::Buffer≺double∗≻.new(speeds_ptr, 3)
            data = buffer_outer[2]
            buffer_inner = Rice::Buffer≺double≻.new(data, 1)
            buffer_inner[0])";

  result = m.module_eval(code);
  ASSERT_EQUAL(66.0, detail::From_Ruby<double>().convert(result));
}

namespace
{
  void updatePtr(int* ptr)
  {
    *ptr = 5;
  }
}

TESTCASE(update_ptr)
{
  define_buffer<int>();
  Module m = define_module("Testing");
  m.define_module_function("update_pointer", &updatePtr);

  std::string code = R"(buffer = Rice::Buffer≺int≻.new(0)
                        update_pointer(buffer.data)
                        buffer.to_ary(1).first)";

  Object result = m.module_eval(code);
  ASSERT_EQUAL(5, detail::From_Ruby<int>().convert(result));

  code = R"(buffer = Rice::Buffer≺int≻.new(0)
            update_pointer(buffer.data)
            buffer[0])";

  result = m.module_eval(code);
  ASSERT_EQUAL(5, detail::From_Ruby<int>().convert(result));

  code = R"(buffer = Rice::Buffer≺int≻.new(0)
            update_pointer(buffer.data)
            buffer[1])";

  ASSERT_EXCEPTION_CHECK(
    Exception,
    m.module_eval(code),
    ASSERT_EQUAL("index 1 outside of bounds: 0..1", ex.what())
  );
}

TESTCASE(update_buffer)
{
  define_buffer<int>();
  Module m = define_module("Testing");

  std::string code = R"(buffer = Rice::Buffer≺int≻.new(0)
                        buffer[0] = 8
                        buffer[0])";

  Object result = m.module_eval(code);
  ASSERT_EQUAL(8, detail::From_Ruby<int>().convert(result));

  code = R"(buffer = Rice::Buffer≺int≻.new(0)
            buffer[1] = 9
            buffer[1])";

  ASSERT_EXCEPTION_CHECK(
    Exception,
    m.module_eval(code),
    ASSERT_EQUAL("index 1 outside of bounds: 0..1", ex.what())
  );
}

TESTCASE(update_buffer_ptr)
{
  define_buffer<int*>();

  Module m = define_module("Testing");

  std::string code = R"(buffer = Rice::Buffer≺int∗≻.new([[0, 1], [2, 3]])
                        inner = Rice::Buffer≺int≻.new(buffer[1], 2)
                        inner[1] = 9
                        inner[1])";

  Object result = m.module_eval(code);
  ASSERT_EQUAL(9, detail::From_Ruby<int>().convert(result));
}

TESTCASE(BytesCopies)
{
  define_buffer<int>();

  Module m = define_module("BufferTesting");

  // The string must not refer to the buffer's memory because it can outlive the buffer
  std::string code = R"(buffer = Rice::Buffer≺int≻.new([1, 2, 3])
                        bytes = buffer.bytes
                        two = buffer.bytes(2)
                        buffer[0] = 9
                        [bytes.unpack("i*"), two.unpack("i*"), buffer.bytes.unpack("i*")])";
  Array result = m.instance_eval(code);
  ASSERT_EQUAL("[[1, 2, 3], [1, 2], [9, 2, 3]]", result.inspect().str());
}

TESTCASE(to_s)
{
  define_buffer<unsigned char>();
  Module m = define_module("Testing");

  std::string code = R"(buffer = Rice::Buffer≺unsigned char≻.new([0, 127, 128, 255, 256, -128, -129, -255])
                        buffer.to_s)";
  String result = m.instance_eval(code);
  ASSERT_EQUAL("Buffer<type: unsigned char*, size: 8>", result.c_str());

  Buffer<unsigned char> buffer(nullptr);
  result = buffer.toString();
  ASSERT_EQUAL("Buffer<type: unsigned char*, size: 0>", result.c_str());
}

namespace
{
  class MyClassBuf
  {
  public:
    MyClassBuf(int id) : id(id)
    {
    }

   // MyClassBuf& operator=(const MyClassBuf&) = delete;

    int id;
  };

  static MyClassBuf myClassBufs[] = { 1,2,3 };
  static MyClassBuf* myClassBufsPtr[] = { new MyClassBuf(1), new MyClassBuf(2), new MyClassBuf(3) };

  MyClassBuf* classBufs()
  {
    return myClassBufs;
  }

  MyClassBuf** classBufsPtr()
  {
    return myClassBufsPtr;
  }

  size_t sumIds(const MyClassBuf* myClasses, size_t count)
  {
    int result = 0;
    for (size_t i = 0; i < count; i++)
    {
      const MyClassBuf& myClass = myClasses[i];
      result += myClass.id;
    }
    return result;
  }

  size_t sumIds(const MyClassBuf** myClasses, size_t count)
  {
    int result = 0;
    for (size_t i = 0; i < count; i++)
    {
      const MyClassBuf* myClass = myClasses[i];
        result += myClass->id;
    }
    return result;
  }
}

TESTCASE(array_of_objects)
{
  define_buffer<MyClassBuf>();

  define_class<MyClassBuf>("MyClassBuf").
    define_constructor(Constructor<MyClassBuf, int>()).
    define_attr("id", &MyClassBuf::id);

  std::string code = R"(array = [MyClassBuf.new(0), MyClassBuf.new(1)]
                        buffer = Rice::Buffer≺AnonymousNamespace꞉꞉MyClassBuf≻.new(array)
                        buffer[1].id)";

  Module m = define_module("Testing");
  Object result = m.module_eval(code);
  ASSERT_EQUAL(1, detail::From_Ruby<int>().convert(result));
}

TESTCASE(update_array_of_objects)
{
  define_buffer<MyClassBuf>();

  define_class<MyClassBuf>("MyClassBuf").
    define_constructor(Constructor<MyClassBuf, int>()).
    define_attr("id", &MyClassBuf::id);

  std::string code = R"(array = [MyClassBuf.new(0), MyClassBuf.new(1)]
                        buffer = Rice::Buffer≺AnonymousNamespace꞉꞉MyClassBuf≻.new(array)
                        buffer[1] = MyClassBuf.new(8)
                        buffer[1].id)";

  Module m = define_module("Testing");
  Object result = m.module_eval(code);
  ASSERT_EQUAL(8, detail::From_Ruby<int>().convert(result));
}

TESTCASE(PointerBytes)
{
  define_buffer<int*>();
  define_buffer<MyClassBuf*>();

  define_class<MyClassBuf>("MyClassBuf").
    define_constructor(Constructor<MyClassBuf, int>());

  // The bytes of a buffer of pointers are the pointers
  Module m = define_module("Testing");
  Data_Object<Buffer<int*>> ints = m.module_eval("Rice::Buffer≺int∗≻.new([[1, 2], [3], [4]])");
  String bytes = ints.call("bytes");
  ASSERT_EQUAL((long)(3 * sizeof(int*)), (long)RSTRING_LEN(bytes.value()));
  ASSERT_EQUAL(0, memcmp(RSTRING_PTR(bytes.value()), ints->ptr(), 3 * sizeof(int*)));

  bytes = ints.call("bytes", 2);
  ASSERT_EQUAL((long)(2 * sizeof(int*)), (long)RSTRING_LEN(bytes.value()));
  ASSERT_EQUAL(0, memcmp(RSTRING_PTR(bytes.value()), ints->ptr(), 2 * sizeof(int*)));

  Data_Object<Buffer<MyClassBuf*>> objects = m.module_eval("Rice::Buffer≺AnonymousNamespace꞉꞉MyClassBuf∗≻.new([MyClassBuf.new(1), MyClassBuf.new(2)])");
  bytes = objects.call("bytes");
  ASSERT_EQUAL((long)(2 * sizeof(MyClassBuf*)), (long)RSTRING_LEN(bytes.value()));
  ASSERT_EQUAL(0, memcmp(RSTRING_PTR(bytes.value()), objects->ptr(), 2 * sizeof(MyClassBuf*)));
}

TESTCASE(pointer_of_objects)
{
  define_buffer<MyClassBuf>();
  define_buffer<MyClassBuf*>();

  Module m = define_module("Testing").
    define_module_function("class_buffs", &classBufs, ReturnBuffer()).
    define_module_function("class_buffs_ptr", &classBufsPtr, ReturnBuffer());

  define_class<MyClassBuf>("MyClassBuf").
    define_constructor(Constructor<MyClassBuf, int>()).
    define_attr("id", &MyClassBuf::id);

  std::string code = R"(buffer = Rice::Buffer≺AnonymousNamespace꞉꞉MyClassBuf≻.new(class_buffs, 3)
                        buffer[1].id)";

  Object result = m.module_eval(code);
  ASSERT_EQUAL(2, detail::From_Ruby<int>().convert(result));

  code = R"(buffer = Rice::Buffer≺AnonymousNamespace꞉꞉MyClassBuf∗≻.new(class_buffs_ptr, 3)
            buffer[2].id)";

  result = m.module_eval(code);
  ASSERT_EQUAL(3, detail::From_Ruby<int>().convert(result));
}

TESTCASE(KeepAlive)
{
  define_buffer<int>();
  define_buffer<int*>();
  define_buffer<MyClassBuf>();
  define_buffer<MyClassBuf*>();

  define_class<MyClassBuf>("MyClassBuf").
    define_constructor(Constructor<MyClassBuf, int>());

  // Each expression returns an object that uses memory that belongs to other objects, so they must stay alive
  Module m = define_module("Testing");
  for (const auto& [klass, count, expression] : {
    std::tuple<std::string, int, std::string>
    { "Rice::Buffer≺int≻", 1, "Rice::Buffer≺int≻.new([1, 2]).data" },
    { "Rice::Buffer≺int≻", 2, "Rice::Buffer≺int≻.new([1, 2]).data.buffer" },
    { "Rice::Buffer≺int≻", 2, "Rice::Buffer≺int≻.new(Rice::Buffer≺int≻.new([1, 2]).data, 2)" },
    { "Rice::Buffer≺int∗≻", 1, "Rice::Buffer≺int∗≻.new([[1, 2]])[0]" },
    { "Rice::Buffer≺int∗≻", 1, "Rice::Buffer≺int∗≻.new([[1, 2]]).to_ary[0]" },
    { "Rice::Buffer≺AnonymousNamespace꞉꞉MyClassBuf≻", 1, "Rice::Buffer≺AnonymousNamespace꞉꞉MyClassBuf≻.new([MyClassBuf.new(1)])[0]" },
    { "Rice::Buffer≺AnonymousNamespace꞉꞉MyClassBuf≻", 1, "Rice::Buffer≺AnonymousNamespace꞉꞉MyClassBuf≻.new([MyClassBuf.new(1)]).to_ary[0]" },
    { "MyClassBuf", 1, "Rice::Buffer≺AnonymousNamespace꞉꞉MyClassBuf∗≻.new([MyClassBuf.new(1)])" } })
  {
    std::string code = R"(
      3.times { GC.start }
      before = ObjectSpace.each_object()" + klass + R"().count
      objects = 100.times.map { )" + expression + R"( }
      3.times { GC.start }
      ObjectSpace.each_object()" + klass + R"().count - before
    )";
    Object alive = m.module_eval(code);

    // A few objects from before the test can be freed during the test
    ASSERT((detail::From_Ruby<int>().convert(alive) >= 100 * count - 10));
  }
}

TESTCASE(ReturnBufferOptions)
{
  // Setting an option must not change a ReturnBuffer to a Return
  ASSERT((std::is_same_v<decltype(ReturnBuffer().keepAlive()), ReturnBuffer&>));
  ASSERT((std::is_same_v<decltype(ReturnBuffer().takeOwnership()), ReturnBuffer&>));
}

TESTCASE(update_pointer_of_objects)
{
  define_buffer<MyClassBuf*>();

  Module m = define_module("Testing").
    define_module_function("class_buffs", &classBufs).
    define_module_function("class_buffs_ptr", &classBufsPtr);

  define_class<MyClassBuf>("MyClassBuf").
    define_constructor(Constructor<MyClassBuf, int>()).
    define_attr("id", &MyClassBuf::id);

  std::string code = R"(buffer = Rice::Buffer≺AnonymousNamespace꞉꞉MyClassBuf∗≻.new(class_buffs_ptr, 3)
                        inner = Rice::Buffer≺AnonymousNamespace꞉꞉MyClassBuf≻.new(buffer[2], 1)
                        inner[0] = MyClassBuf.new(7)
                        inner[0].id)";

  Object result = m.module_eval(code);
  ASSERT_EQUAL(7, detail::From_Ruby<int>().convert(result));

  code = R"(buffer = Rice::Buffer≺AnonymousNamespace꞉꞉MyClassBuf∗≻.new(class_buffs_ptr, 3)
            buffer[2] = MyClassBuf.new(9)
            buffer[2].id)";

  result = m.module_eval(code);
  ASSERT_EQUAL(9, detail::From_Ruby<int>().convert(result));
}

namespace
{
  // Keeps track of how many instances have not been freed
  class CountedBuf
  {
  public:
    static inline int count = 0;

    CountedBuf() { count++; }
    CountedBuf(const CountedBuf&) { count++; }
    CountedBuf& operator=(const CountedBuf&) = default;
    ~CountedBuf() { count--; }
  };
}

TESTCASE(FreesObjects)
{
  define_class<CountedBuf>("CountedBuf").
    define_constructor(Constructor<CountedBuf>());
  define_buffer<CountedBuf>();

  Module m = define_module("Testing");
  std::string code = R"(
    200.times { Rice::Buffer≺AnonymousNamespace꞉꞉CountedBuf≻.new([CountedBuf.new, CountedBuf.new]) }
    3.times { GC.start }
  )";
  m.module_eval(code);
  ASSERT((CountedBuf::count < 50));

  // Only the first object is copied before the exception
  code = R"(
    200.times do
      Rice::Buffer≺AnonymousNamespace꞉꞉CountedBuf≻.new([CountedBuf.new, "a string"])
    rescue => error
      error
    end
    3.times { GC.start }
  )";
  m.module_eval(code);
  ASSERT((CountedBuf::count < 50));
}

TESTCASE(MoveAssignmentFreesObjects)
{
  define_class<CountedBuf>("CountedBuf").
    define_constructor(Constructor<CountedBuf>());

  Module m = define_module("Testing");
  Array array = m.module_eval("3.times.map { CountedBuf.new }");
  int before = CountedBuf::count;
  {
    Buffer<CountedBuf> buffer(array.value());
    buffer = Buffer<CountedBuf>(array.value());
    ASSERT_EQUAL(3u, buffer.size());
    ASSERT_EQUAL(before + 3, CountedBuf::count);
  }
  ASSERT_EQUAL(before, CountedBuf::count);
}

TESTCASE(array_of_const_objects)
{
  define_buffer<const MyClassBuf*>();

  define_class<MyClassBuf>("MyClassBuf").
    define_constructor(Constructor<MyClassBuf, int>()).
    define_attr("id", &MyClassBuf::id);

  std::string code = R"(array = [MyClassBuf.new(0), MyClassBuf.new(1)]
                        buffer = Rice::Buffer≺AnonymousNamespace꞉꞉MyClassBuf∗≻.new(array)
                        buffer[1].id)";

  Module m = define_module("Testing");
  Object result = m.module_eval(code);
  ASSERT_EQUAL(1, detail::From_Ruby<int>().convert(result));

  code = R"(array = [MyClassBuf.new(0), MyClassBuf.new(1)]
            buffer = Rice::Buffer≺AnonymousNamespace꞉꞉MyClassBuf∗≻.new(array)
            my_class = buffer[1]
            my_class.id)";

  result = m.module_eval(code);
  ASSERT_EQUAL(1, detail::From_Ruby<int>().convert(result));
}

TESTCASE(array_of_objects_ptr)
{
  define_buffer<MyClassBuf*>();

  define_class<MyClassBuf>("MyClassBuf").
    define_constructor(Constructor<MyClassBuf, int>()).
    define_attr("id", &MyClassBuf::id);

  std::string code = R"(array = [MyClassBuf.new(0), MyClassBuf.new(1)]
                        buffer = Rice::Buffer≺AnonymousNamespace꞉꞉MyClassBuf∗≻.new(array)
                        buffer[1].id)";

  Module m = define_module("Testing");
  Object result = m.module_eval(code);
  ASSERT_EQUAL(1, detail::From_Ruby<int>().convert(result));

  code = R"(array = [MyClassBuf.new(0), MyClassBuf.new(1)]
            buffer = Rice::Buffer≺AnonymousNamespace꞉꞉MyClassBuf∗≻.new(array)
            my_class = buffer[1]
            my_class.id)";

  result = m.module_eval(code);
  ASSERT_EQUAL(1, detail::From_Ruby<int>().convert(result));
}

TESTCASE(pass_objects)
{
  Module m = define_module("Testing");
  m.define_module_function<size_t(*)(const MyClassBuf*, size_t)>("sum_ids", &sumIds, ArgBuffer("myClasses"));
  m.define_module_function<size_t(*)(const MyClassBuf**, size_t)>("sum_ids_ptr", &sumIds, ArgBuffer("myClasses"));

  define_class_under<MyClassBuf>(m, "MyClassBuf").
    define_constructor(Constructor<MyClassBuf, int>()).
    define_attr("id", &MyClassBuf::id);

  std::string code = R"(array = [MyClassBuf.new(5), MyClassBuf.new(7)]
                        buffer = Rice::Buffer≺AnonymousNamespace꞉꞉MyClassBuf≻.new(array)
                        sum_ids(buffer.data, buffer.size))";

  Object result = m.module_eval(code);
  ASSERT_EQUAL(12, detail::From_Ruby<int>().convert(result));

  code = R"(array = [MyClassBuf.new(5), MyClassBuf.new(7)]
            buffer = Rice::Buffer≺AnonymousNamespace꞉꞉MyClassBuf∗≻.new(array)
            sum_ids_ptr(buffer.data, buffer.size))";

  result = m.module_eval(code);
  ASSERT_EQUAL(12, detail::From_Ruby<int>().convert(result));
}

namespace
{
  static int value1 = 42;
  static int value2 = 84;
  static void* voidPtrs[] = { &value1, &value2 };

  void** getVoidPtrs()
  {
    return voidPtrs;
  }

  void setVoidPtr(void** ptr, void* value)
  {
    *ptr = value;
  }
}

TESTCASE(void_pointer)
{
  // Test that Buffer<void*> can be created and used
  // This is a minimal wrapper - no Ruby array conversion support
  void** ptrs = getVoidPtrs();
  Buffer<void*> buffer(ptrs, 2);

  ASSERT_EQUAL(2, (int)buffer.size());
  ASSERT_EQUAL(ptrs, buffer.ptr());
  ASSERT_EQUAL(&value1, buffer.ptr()[0]);
  ASSERT_EQUAL(&value2, buffer.ptr()[1]);

  // Test release
  void** released = buffer.release();
  ASSERT_EQUAL(ptrs, released);
}

TESTCASE(void_pointer_function)
{
  // Test that functions with void** parameters can be wrapped
  Module m = define_module("Testing");
  m.define_module_function("get_void_ptrs", &getVoidPtrs, ReturnBuffer());
  m.define_module_function("set_void_ptr", &setVoidPtr);

  // This should compile and run without errors
  void** result = getVoidPtrs();
  ASSERT_EQUAL(&value1, result[0]);
}

namespace
{
  static int defaultIntBuffer[] = { 10, 20, 30 };
  static int secretNumber = 42;

  int processIntBuffer(int* buffer, size_t size)
  {
    int sum = 0;
    for (size_t i = 0; i < size; i++)
    {
      sum += buffer[i];
    }
    return sum;
  }

  int processIntBufferWithDefault(int* buffer = defaultIntBuffer, size_t size = 3)
  {
    return processIntBuffer(buffer, size);
  }

  int processVoidPtrWithDefault(void* ptr = &secretNumber)
  {
    return *static_cast<int*>(ptr);
  }
}

TESTCASE(arg_buffer_int_default)
{
  define_buffer<int>();
  Module m = define_module("Testing");
  m.define_module_function("process_int_buffer", &processIntBufferWithDefault,
    ArgBuffer("buffer") = static_cast<int*>(defaultIntBuffer), Arg("size") = static_cast<size_t>(3));

  // Call with no arguments - should use defaults (10 + 20 + 30 = 60)
  std::string code = R"(process_int_buffer())";
  Object result = m.module_eval(code);
  ASSERT_EQUAL(60, detail::From_Ruby<int>().convert(result));

  // Call with buffer
  code = R"(buffer = Rice::Buffer≺int≻.new([1, 2, 3])
            process_int_buffer(buffer.data, buffer.size))";
  result = m.module_eval(code);
  ASSERT_EQUAL(6, detail::From_Ruby<int>().convert(result));
}

TESTCASE(arg_buffer_void_default)
{
  Module m = define_module("Testing");
  m.define_module_function("process_void_ptr", &processVoidPtrWithDefault,
    ArgBuffer("ptr") = static_cast<void*>(&secretNumber));

  // Call with no arguments - should use default (42)
  std::string code = R"(process_void_ptr())";
  Object result = m.module_eval(code);
  ASSERT_EQUAL(42, detail::From_Ruby<int>().convert(result));
}

TESTCASE(StringSize)
{
  define_buffer<short>();
  define_buffer<int>();
  define_buffer<double>();

  Module m = define_module("BufferTesting");

  std::string code = R"(bytes = [1, 2, 3].pack("s*")
                        buffer = Rice::Buffer≺short≻.new(bytes)
                        [buffer.size, buffer.to_ary, buffer.bytes == bytes])";
  Array result = m.instance_eval(code);
  ASSERT_EQUAL("[3, [1, 2, 3], true]", result.inspect().str());

  code = R"(bytes = [1, 2, 3].pack("i*")
            buffer = Rice::Buffer≺int≻.new(bytes)
            [buffer.size, buffer.to_ary, buffer.bytes == bytes])";
  result = m.instance_eval(code);
  ASSERT_EQUAL("[3, [1, 2, 3], true]", result.inspect().str());

  code = R"(bytes = [1.5, 2.5, 3.5].pack("d*")
            buffer = Rice::Buffer≺double≻.new(bytes)
            [buffer.size, buffer.to_ary, buffer.bytes == bytes])";
  result = m.instance_eval(code);
  ASSERT_EQUAL("[3, [1.5, 2.5, 3.5], true]", result.inspect().str());
}

TESTCASE(StringSizePartial)
{
  define_buffer<int>();

  Module m = define_module("BufferTesting");

  // 5 bytes need two ints, the second one is padded with zeros
  std::string code = R"(buffer = Rice::Buffer≺int≻.new("12345")
                        [buffer.size, buffer.bytes])";
  Array result = m.instance_eval(code);
  ASSERT_EQUAL(R"([2, "12345\x00\x00\x00"])", result.inspect().str());

  code = R"(buffer = Rice::Buffer≺int≻.new("")
            [buffer.size, buffer.bytes])";
  result = m.instance_eval(code);
  ASSERT_EQUAL(R"([0, ""])", result.inspect().str());
}

TESTCASE(ElementsWithoutPackDirective)
{
  // Ruby's Array#pack and String#unpack do not support long double or bool
  define_buffer<long double>();
  define_buffer<long double*>();
  define_buffer<bool>();

  Module m = define_module("Testing");
  m.define_module_function("sum_long_doubles", [](long double* values, int size) -> double
  {
    long double result = 0;
    for (int i = 0; i < size; i++)
    {
      result += values[i];
    }
    return (double)result;
  }, ArgBuffer("values"), Arg("size"));
  m.define_module_function("sum_long_double_arrays", [](long double** values) -> double
  {
    return (double)(values[0][0] + values[0][1] + values[1][0] + values[1][1]);
  }, ArgBuffer("values"));

  std::string code = R"(
    buffer = Rice::Buffer≺long double≻.new([1.5, 2, -3.25])
    [buffer.size, buffer[1], buffer.to_ary, Testing.sum_long_doubles(buffer.data, buffer.size)]
  )";
  Array result = m.module_eval(code);
  ASSERT_EQUAL("[3, 2.0, [1.5, 2.0, -3.25], 0.25]", result.inspect().str());

  code = R"(
    buffer = Rice::Buffer≺long double∗≻.new([[1, 2], [3, 4.5]])
    Testing.sum_long_double_arrays(buffer.data)
  )";
  Object sum = m.module_eval(code);
  ASSERT_EQUAL(10.5, detail::From_Ruby<double>().convert(sum));

  code = R"(
    buffer = Rice::Buffer≺bool≻.new([true, false, nil, true])
    [buffer.size, buffer[0], buffer.to_ary]
  )";
  result = m.module_eval(code);
  ASSERT_EQUAL("[4, true, [true, false, false, true]]", result.inspect().str());
}

TESTCASE(pointer_buffer_index_out_of_range)
{
  define_buffer<int*>();
  Module m = define_module("Testing");

  String result = m.module_eval("Rice::Buffer≺int∗≻.new([[1, 2]])[0].class.name");
  ASSERT_EQUAL("Rice::Pointer≺int≻", result.c_str());

  ASSERT_EXCEPTION_CHECK(
    Exception,
    m.module_eval("Rice::Buffer≺int∗≻.new([[1, 2]])[1]"),
    ASSERT_EQUAL(rb_eIndexError, rb_class_of(ex.value()))
  );
}
