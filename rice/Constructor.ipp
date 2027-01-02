namespace Rice
{
  template<typename T, typename...Parameter_Ts>
  class Constructor
  {
  public:
    static constexpr std::size_t arity = sizeof...(Parameter_Ts);

    static constexpr bool isCopyConstructor()
    {
      if constexpr (arity == 1)
      {
        using Arg_Types = std::tuple<Parameter_Ts...>;
        using First_Arg_T = std::tuple_element_t<0, Arg_Types>;
        return (arity == 1 &&
                std::is_lvalue_reference_v<First_Arg_T> &&
                std::is_same_v<T, detail::intrinsic_type<First_Arg_T>>);
      }
      else
      {
        return false;
      }
    }

    static constexpr bool isMoveConstructor()
    {
      if constexpr (arity == 1)
      {
        using Arg_Types = std::tuple<Parameter_Ts...>;
        using First_Arg_T = std::tuple_element_t<0, Arg_Types>;
        return (arity == 1 &&
          std::is_rvalue_reference_v<First_Arg_T> &&
          std::is_same_v<T, detail::intrinsic_type<First_Arg_T>>);
      }
      else
      {
        return false;
      }
    }

    static void initialize(VALUE self, Parameter_Ts...args)
    {
      // Call C++ constructor
      T* data = new T(std::forward<Parameter_Ts>(args)...);
      detail::wrapConstructed<T>(self, Data_Type<T>::ruby_data_type(), data);
    }

    // Takes VALUE (via Arg.setValue()) instead of const T& so we have access to
    // both Ruby wrappers and can copy the keepAlive list from the original to the clone.
    static VALUE initialize_copy(VALUE self, VALUE other)
    {
      T* otherData = detail::unwrap<T>(other, Data_Type<T>::ruby_data_type(), false);
      T* data = new T(*otherData);
      detail::wrapConstructed<T>(self, Data_Type<T>::ruby_data_type(), data, other);
      return self;
    }

  };

  //! Special-case Constructor used when defining Directors.
  template<typename T, typename...Parameter_Ts>
  class Constructor<T, Object, Parameter_Ts...>
  {
    public:
      static constexpr bool isCopyConstructor()
      {
        return false;
      }

      static constexpr bool isMoveConstructor()
      {
        return false;
      }

      static void initialize(Object self, Parameter_Ts...args)
      {
        // Call C++ constructor
        T* data = new T(self, std::forward<Parameter_Ts>(args)...);
        detail::WrapperBase* wrapper = detail::wrapConstructed<T>(self.value(), Data_Type<T>::ruby_data_type(), data);

        // The Director stores self. Marking self does not keep it alive, because only self does so, but
        // it does stop the garbage collector from moving it.
        wrapper->addKeepAlive(self.value());
      }
  };
}
