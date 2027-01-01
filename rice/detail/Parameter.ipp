namespace Rice::detail
{
  // -----------  ParameterAbstract ----------------
  inline ParameterAbstract::ParameterAbstract(std::unique_ptr<Arg>&& arg) : arg_(std::move(arg))
  {
  }

  inline ParameterAbstract::ParameterAbstract(const ParameterAbstract& other)
  {
    this->arg_ = std::make_unique<Arg>(*other.arg_);
  }

  inline Arg* ParameterAbstract::arg()
  {
    return this->arg_.get();
  }

  // -----------  Parameter ----------------
  template<typename T>
  inline Parameter<T>::Parameter(std::unique_ptr<Arg>&& arg) : ParameterAbstract(std::move(arg)), 
    fromRuby_(this->arg()), toRuby_(this->arg())
  {
  }

  template<typename T>
  inline double Parameter<T>::matches(std::optional<VALUE>& valueOpt)
  {
    if (!valueOpt.has_value())
    {
      return Convertible::None;
    }
    else if (this->arg()->isValue())
    {
      return Convertible::Exact;
    }

    VALUE value = valueOpt.value();

    // Check with FromRuby if the VALUE is convertible to C++
    double result = this->fromRuby_.is_convertible(value);

    // TODO this is ugly and hacky and probably doesn't belong here.
    // Some Ruby objects like Proc and Set (in Ruby 4+) are also RUBY_T_DATA so we have to check for them
    if (result == Convertible::Exact && rb_type(value) == RUBY_T_DATA)
    {
      bool isBuffer = dynamic_cast<ArgBuffer*>(this->arg()) ? true : false;
      if ((!isBuffer && Data_Type<detail::intrinsic_type<T>>::is_descendant(value)) ||
          (isBuffer && Data_Type<Pointer<detail::intrinsic_type<T>>>::is_descendant(value)))
      {
        bool isConst = WrapperBase::isConst(value);

        // Do not send a const value to a non-const parameter
        if (isConst && !is_const_any_v<T>)
        {
          result = Convertible::None;
        }
        // Existing wrapped Ruby objects should prefer borrowing overloads to
        // rvalue-reference overloads so they are not silently moved-from.
        else if constexpr (std::is_rvalue_reference_v<T>)
        {
          result = Convertible::RValueMismatch;
        }
        // It is ok to send a non-const value to a const parameter but
        // prefer non-const to non-const by slightly decreasing the score
        else if (!isConst && is_const_any_v<T>)
        {
          result = Convertible::ConstMismatch;
        }
      }
    }

    return result;
  }

#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable: 4702)  // unreachable code
#endif

  template<typename T>
  inline T Parameter<T>::convertToNative(std::optional<VALUE>& valueOpt)
  {
    /* In general the compiler will convert T to const T, but that does not work for converting
       T** to const T** (see see https://isocpp.org/wiki/faq/const-correctness#constptrptr-conversion)
       which comes up in the OpenCV bindings.

       An alternative solution is updating From_Ruby#convert to become a templated function that specifies
       the return type. That works but requires a lot more code changes for this one case and is not
       backwards compatible. */

    if constexpr (is_pointer_pointer_v<T> && !std::is_convertible_v<remove_cv_recursive_t<T>, T>)
    {
      return (T)this->fromRuby_.convert(valueOpt.value());
    }
    else if (valueOpt.has_value())
    {
      if constexpr (std::is_lvalue_reference_v<T> && std::is_pointer_v<std::remove_reference_t<T>>)
      {
        // Without the cast, converting T*& to const T* const& returns a reference to a temporary pointer
        return const_cast<T>(this->fromRuby_.convert(valueOpt.value()));
      }
      else
      {
        return this->fromRuby_.convert(valueOpt.value());
      }
    }
    else if constexpr (std::is_rvalue_reference_v<T>)
    {
      // Rvalue-reference parameters cannot safely use stored default values.
      // Materializing them from std::any would require moving from shared state.
    }
    // Remember std::is_copy_constructible_v<std::vector<std::unique_ptr<T>>>> returns true. Sigh.
    // So special case vector handling
    else if constexpr (detail::is_std_vector_v<detail::intrinsic_type<T>>)
    {
      if constexpr (std::is_copy_constructible_v<typename detail::intrinsic_type<T>::value_type>)
      {
        if (this->arg()->hasDefaultValue())
        {
          return this->arg()->template defaultValue<T>();
        }
      }
    }
    // Incomplete types can't have default values (std::any requires complete types)
    else if constexpr (!is_complete_v<intrinsic_type<T>>)
    {
      // No default value possible for incomplete types
    }
    else if constexpr (std::is_copy_constructible_v<T>)
    {
      if (this->arg()->hasDefaultValue())
      {
        return this->arg()->template defaultValue<T>();
      }
    }

    // This can be unreachable code
    throw std::invalid_argument("Could not convert Ruby value");
  }

#ifdef _MSC_VER
#pragma warning(pop)
#endif

  template<typename T>
  inline VALUE Parameter<T>::convertToRuby(T& object)
  {
    return this->toRuby_.convert(object);
  }

  template<typename T>
  inline VALUE Parameter<T>::defaultValueRuby()
  {
    using To_Ruby_T = remove_cv_recursive_t<T>;

    if (!this->arg()->hasDefaultValue())
    {
      throw std::runtime_error("No default value set for " + this->arg()->name);
    }

    if constexpr (!is_complete_v<intrinsic_type<T>>)
    {
      // Only pointers to incomplete types can have
      // default values (e.g., void* or Impl*), since the pointer itself is complete.
      // References and values of incomplete types cannot be stored in std::any.
      if constexpr (std::is_pointer_v<std::remove_reference_t<T>>)
      {
        T defaultValue = this->arg()->template defaultValue<T>();
        return this->toRuby_.convert((To_Ruby_T)defaultValue);
      }
      else
      {
        throw std::runtime_error("Default value not allowed for incomple type. Parameter " + this->arg()->name);
      }
    }
    else if constexpr (std::is_constructible_v<std::remove_cv_t<T>, std::remove_cv_t<std::remove_reference_t<T>>&>)
    {
      // Remember std::is_copy_constructible_v<std::vector<std::unique_ptr<T>>>> returns true. Sigh.
      // So special case vector handling
      if constexpr (detail::is_std_vector_v<detail::intrinsic_type<T>>)
      {
        if constexpr (std::is_copy_constructible_v<typename detail::intrinsic_type<T>::value_type>)
        {
          T defaultValue = this->arg()->template defaultValue<T>();
          return this->toRuby_.convert(defaultValue);
        }
        else
        {
          throw std::runtime_error("Default value not allowed for parameter " + this->arg()->name);
        }
      }
      else
      {
        T defaultValue = this->arg()->template defaultValue<T>();
        return this->toRuby_.convert((To_Ruby_T)defaultValue);
      }
    }
    else
    {
      throw std::runtime_error("Default value not allowed for parameter " + this->arg()->name);
    }
  }

  template<typename T>
  inline std::string Parameter<T>::cppTypeName()
  {
    detail::TypeDetail<T> typeDetail;
    return typeDetail.simplifiedName();
  }

  template<typename T>
  inline VALUE Parameter<T>::klass()
  {
    TypeDetail<T> typeDetail;
    return typeDetail.rubyKlass();
  }
}
