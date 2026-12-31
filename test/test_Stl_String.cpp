#include "unittest.hpp"
#include "embed_ruby.hpp"
#include <rice/rice.hpp>
#include <ruby/encoding.h>
#include <rice/stl.hpp>

#include <optional>

using namespace Rice;

TESTSUITE(StlString);

SETUP(StlString)
{
  embed_ruby();
}

TEARDOWN(StlString)
{
  rb_gc_start();
}

TESTCASE(std_string_to_ruby)
{
  ASSERT(rb_equal(String("").value(), detail::to_ruby(std::string(""))));
  ASSERT(rb_equal(String("foo").value(), detail::to_ruby(std::string("foo"))));
}

TESTCASE(std_string_to_ruby_encoding)
{
  VALUE value = detail::to_ruby(std::string("Some String"));
  Object object(value);
  Object encoding = object.call("encoding");
  Object encodingName = encoding.call("name");
  std::string result = detail::From_Ruby<std::string>().convert(encodingName);
  if(result != "ASCII-8BIT" && result != "US-ASCII" && result != "UTF-8") {
    FAIL("Encoding incorrect", "ASCII-8BIT, US-ASCII, or UTF-8 (Windows)", result);
  }
}

TESTCASE(std_string_to_ruby_encoding_utf8)
{
  rb_encoding* defaultEncoding = rb_default_external_encoding();
  
  VALUE utf8Encoding = rb_enc_from_encoding(rb_utf8_encoding());
  rb_enc_set_default_external(utf8Encoding);

  VALUE value = detail::to_ruby(std::string("Some String"));
  Object object(value);
  Object encoding = object.call("encoding");
  Object encodingName = encoding.call("name");
  ASSERT_EQUAL("UTF-8", detail::From_Ruby<std::string>().convert(encodingName));

  rb_enc_set_default_external(rb_enc_from_encoding(defaultEncoding));
}

TESTCASE(std_string_from_ruby)
{
  ASSERT_EQUAL(std::string(""), detail::From_Ruby<std::string>().convert(rb_str_new2("")));
  ASSERT_EQUAL(std::string("foo"), detail::From_Ruby<std::string>().convert(rb_str_new2("foo")));

  ASSERT_EXCEPTION_CHECK(
    Exception,
    detail::From_Ruby<std::string>().convert(rb_float_new(15.512)),
    ASSERT_EQUAL("wrong argument type Float (expected String)", ex.what())
  );
}

TESTCASE(std_string_to_ruby_with_binary)
{
  Rice::String got = detail::to_ruby(std::string("\000test", 5));

  ASSERT_EQUAL(String(std::string("\000test", 5)), got);
  ASSERT_EQUAL(5ul, got.length());
}

TESTCASE(std_string_from_ruby_with_binary)
{
  std::string got = detail::From_Ruby<std::string>().convert(rb_str_new("\000test", 5));
  ASSERT_EQUAL(5ul, got.length());
  ASSERT_EQUAL(std::string("\000test", 5), got);
}

namespace
{
  std::string* nullString()
  {
    return nullptr;
  }

  std::string* helloString()
  {
    static std::string result("hello");
    return &result;
  }

  struct StringHolder
  {
    std::string* text = nullptr;
  };

  std::vector<std::string*> stringPointers()
  {
    return { helloString(), nullptr };
  }
}

TESTCASE(std_string_pointer_null)
{
  Module m = define_module("StringPointerTest");
  m.define_module_function("null_string", &nullString);
  m.define_module_function("hello_string", &helloString);

  Array result = m.module_eval("[null_string, hello_string]");
  ASSERT_EQUAL("[nil, \"hello\"]", result.inspect().str());
}

TESTCASE(std_string_pointer_null_attribute)
{
  Class c = define_class<StringHolder>("StringHolder").
    define_constructor(Constructor<StringHolder>()).
    define_attr("text", &StringHolder::text, AttrAccess::Read);

  Object result = c.call("new").call("text");
  ASSERT(result.is_nil());
}

TESTCASE(std_string_pointer_null_vector)
{
  Module m = define_module("StringPointerTest");
  m.define_module_function("string_pointers", &stringPointers);

  Array result = m.module_eval("[string_pointers[0], string_pointers[1], string_pointers.to_a]");
  ASSERT_EQUAL("[\"hello\", nil, [\"hello\", nil]]", result.inspect().str());
}

TESTCASE(std_string_pointer_buffer)
{
  Module m(rb_mKernel);
  Array array = m.module_eval("[['short'], ['a string that is too long to be stored inside std::string']]");

  Buffer<std::string*> buffer(array.value());
  ASSERT_EQUAL(2u, buffer.size());
  ASSERT_EQUAL("short", *buffer[0]);
  ASSERT_EQUAL("a string that is too long to be stored inside std::string", *buffer[1]);
}

TESTCASE(std_string_pointer_buffer_ruby)
{
  define_buffer<std::string>();
  Data_Type<Buffer<std::string*>> klass = define_buffer<std::string*>();

  Module m = define_module("StringPointerBufferTest");
  m.const_set("StringPointerBuffer", klass);

  std::string code = R"(buffer = StringPointerBuffer.new([["one"], ["two"]])
                        buffer.to_ary.map { |inner| inner.to_ary(1).first })";
  Array result = m.module_eval(code);
  ASSERT_EQUAL("[\"one\", \"two\"]", result.inspect().str());
}
