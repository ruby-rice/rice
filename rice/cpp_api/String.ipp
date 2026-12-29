namespace Rice
{
  inline String::String() : Object(detail::protect(rb_str_new2, ""))
  {
  }

  inline String::String(VALUE v) : Object(v)
  {
    detail::protect(rb_check_type, this->value(), T_STRING);
  }

  inline String::String(Object v) : Object(v)
  {
    detail::protect(rb_check_type, this->value(), T_STRING);
  }

  inline String::String(char const* s) : Object(detail::protect(rb_utf8_str_new_cstr, s))
  {
  }

  inline String::String(std::string const& s) : Object(detail::protect(rb_utf8_str_new, s.data(), (detail::Length_T)s.length()))
  {
  }

  inline String::String(std::string_view const& s) : Object(detail::protect(rb_utf8_str_new, s.data(), (detail::Length_T)s.length()))
  {
  }

  inline String::String(Identifier id) : Object(detail::protect(rb_utf8_str_new_cstr, id.c_str()))
  {
  }

  template <typename... Parameter_Ts>
  inline String String::format(char const* fmt, Parameter_Ts&&...args)
  {
    size_t size = std::snprintf(nullptr, 0, fmt, std::forward<Parameter_Ts>(args)...);
    std::string temp(size, '\0');

    // size+1 avoids truncating the string. Otherwise snprintf writes n - 1 characters
    // to allow space for null character but we don't need that since std::string
    // will add a null character internally at n + 1
    std::snprintf(&temp[0], size + 1, fmt, std::forward<Parameter_Ts>(args)...);

    String s = String(temp.c_str());
    return s;
  }

  inline size_t String::length() const
  {
    return RSTRING_LEN(this->value());
  }

  inline char String::operator[](ptrdiff_t index) const
  {
    return RSTRING_PTR(this->value())[index];
  }

  inline char const* String::c_str() const
  {
    return RSTRING_PTR(this->value());
  }

  inline std::string String::str() const
  {
    return std::string(RSTRING_PTR(this->value()), length());
  }

  template<typename T>
  inline Array String::unpack() const
  {
    return this->call("unpack", detail::RubyType<detail::remove_cv_recursive_t<T>>::packTemplate.c_str());
  }

  inline Identifier String::intern() const
  {
    return rb_intern(c_str());
  }
}

namespace Rice::detail
{
  template<>
  struct Type<String>
  {
    static bool verify()
    {
      return true;
    }

    static VALUE rubyKlass()
    {
      return rb_cString;
    }
  };
  
  template<>
  class To_Ruby<String>
  {
  public:
    To_Ruby() = default;

    explicit To_Ruby(Arg* arg) : arg_(arg)
    {
    }

    VALUE convert(String const& x)
    {
      return x.value();
    }

    private:
    Arg* arg_ = nullptr;
  };

  template<>
  class To_Ruby<String&>
  {
  public:
    To_Ruby() = default;

    explicit To_Ruby(Arg* arg) : arg_(arg)
    {
    }

    VALUE convert(String const& x)
    {
      return x.value();
    }

  private:
    Arg* arg_ = nullptr;
  };

  template<>
  class From_Ruby<String>
  {
  public:
    From_Ruby() = default;

    explicit From_Ruby(Arg* arg) : arg_(arg)
    {
    }

    double is_convertible(VALUE value)
    {
      switch (rb_type(value))
      {
        case RUBY_T_STRING:
          return Convertible::Exact;
          break;
        default:
          return Convertible::None;
      }
    }

    String convert(VALUE value)
    {
      return String(value);
    }

  private:
    Arg* arg_ = nullptr;
  };
}
