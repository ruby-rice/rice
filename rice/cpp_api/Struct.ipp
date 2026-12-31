
namespace Rice
{
  inline Struct& Struct::initialize(Module module, Identifier name)
  {
    Class struct_class(rb_cStruct);

    Object type = struct_class.vcall("new", this->members());

    set_value(type);
    module.const_set(name, type);

    return *this;
  }

  inline Struct& Struct::define_member(Identifier name)
  {
    if (!this->is_nil())
    {
      throw std::runtime_error("struct is already initialized");
    }

    members_.push_back(name.to_sym());

    return *this;
  }

  inline Array Struct::members() const
  {
    if (this->is_nil())
    {
      // Struct is not yet defined
      return Array(members_.begin(), members_.end());
    }
    else
    {
      // Struct is defined, call Ruby API
      return rb_struct_s_members(this->value());
    }
  }

  inline Struct::Instance Struct::new_instance(Array args) const
  {
    Object instance = const_cast<Struct*>(this)->vcall("new", args);
    return Instance(*this, instance);
  }

  inline Struct::Instance::Instance(Struct const& type, Array args) :
    Object(type.new_instance(args)), type_(type)
  {
    detail::protect(rb_check_type, this->value(), T_STRUCT);
  }

  inline Struct::Instance::Instance(Struct const& type, Object s) :
    Object(s), type_(type)
  {
    detail::protect(rb_check_type, this->value(), T_STRUCT);
  }

  inline Struct define_struct()
  {
    return Struct();
  }

  inline Struct::Instance::Proxy::Proxy(Object instance, Object member)
    : Object(detail::protect(rb_struct_aref, instance.value(), member.value()))
    , instance_(instance), member_(member)
  {
  }

  template<typename T>
  inline Object Struct::Instance::Proxy::operator=(T const& value)
  {
    Object o = detail::To_Ruby<detail::remove_cv_recursive_t<T>>().convert(value);
    detail::protect(rb_struct_aset, instance_.value(), member_.value(), o.value());
    this->set_value(o.value());
    return o;
  }

  inline Object Struct::Instance::Proxy::operator=(Proxy const& other)
  {
    // This does not replace this Proxy. It calls the templated operator= above with an
    // Object, which stores the other member's value in the Struct at this Proxy's member.
    return *this = Object(other.value());
  }

  template<typename T>
  inline Struct::Instance::Proxy Struct::Instance::operator[](T index)
  {
    return Proxy(*this, detail::To_Ruby<detail::remove_cv_recursive_t<T>>().convert(index));
  }

  template<>
  inline Struct::Instance::Proxy Struct::Instance::operator[]<Identifier>(Identifier member)
  {
    return Proxy(*this, Symbol(member));
  }

  template<>
  inline Struct::Instance::Proxy Struct::Instance::operator[]<char const*>(char const* name)
  {
    return (*this)[Identifier(name)];
  }

  template<typename T>
  inline Object const Struct::Instance::operator[](T index) const
  {
    Instance instance(*this);
    return instance[index];
  }
}

namespace Rice::detail
{
  template<>
  struct Type<Struct>
  {
    static bool verify()
    {
      return true;
    }

    static VALUE rubyKlass()
    {
      return rb_cStruct;
    }
  };

  template<>
  class To_Ruby<Struct::Instance::Proxy>
  {
  public:
    To_Ruby() = default;

    explicit To_Ruby(Arg* arg) : arg_(arg)
    {
    }

    VALUE convert(Object const& x)
    {
      return x.value();
    }

  private:
    Arg* arg_ = nullptr;
  };
}
