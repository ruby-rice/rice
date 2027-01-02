namespace Rice
{
  namespace detail
  {
    // Can Ruby's Array#pack and String#unpack convert T? They have no directives for bool and long double.
    template<typename T>
    constexpr bool is_packable_v = std::is_fundamental_v<T> && !std::is_same_v<T, bool> && !std::is_same_v<T, long double>;

    // Copies the elements of a Ruby array of fundamental types to a buffer that is big enough to hold them
    template<typename T>
    inline void copyArray(Array array, T* buffer)
    {
      using Intrinsic_T = intrinsic_type<T>;

      if constexpr (is_packable_v<Intrinsic_T>)
      {
        String packed = array.pack<Intrinsic_T>();
        memcpy((void*)buffer, RSTRING_PTR(packed.value()), RSTRING_LEN(packed.value()));
      }
      else
      {
        for (Length_T i = 0; i < array.size(); i++)
        {
          buffer[i] = (T)protect(RubyType<Intrinsic_T>::fromRuby, array[i].value());
        }
      }
    }
  }

  // ----  Buffer<T> ------- 
  template<typename T>
  inline Buffer<T, std::enable_if_t<!std::is_pointer_v<T> && !std::is_void_v<T>>>::Buffer(T* pointer) : m_buffer(pointer)
  {
  }

  template<typename T>
  inline Buffer<T, std::enable_if_t<!std::is_pointer_v<T> && !std::is_void_v<T>>>::Buffer(T* pointer, size_t size) : m_size(size), m_buffer(pointer)
  {
  }

  template <typename T>
  inline Buffer<T, std::enable_if_t<!std::is_pointer_v<T> && !std::is_void_v<T>>>::Buffer(VALUE value) : Buffer(value, 0)
  {
  }

  template <typename T>
  inline Buffer<T, std::enable_if_t<!std::is_pointer_v<T> && !std::is_void_v<T>>>::Buffer(VALUE value, size_t size) : Buffer(static_cast<T*>(nullptr))
  {
    // The constructor above has finished, so if an exception is raised below then the destructor frees the buffer
    if constexpr (std::is_fundamental_v<T>)
    {
      this->fromBuiltinType(value, size);
    }
    else
    {
      this->fromWrappedType(value, size);
    }
  }

  template <typename T>
  inline Buffer<T, std::enable_if_t<!std::is_pointer_v<T> && !std::is_void_v<T>>>::~Buffer()
  {
    if constexpr (std::is_destructible_v<T>)
    {
      if (this->m_owner)
      {
        if (this->m_placed)
        {
          std::destroy_n(this->m_buffer, this->m_size);
          operator delete[]((void*)this->m_buffer);
        }
        else
        {
          delete[] this->m_buffer;
        }
      }
    }
  }

  template <typename T>
  inline void Buffer<T, std::enable_if_t<!std::is_pointer_v<T> && !std::is_void_v<T>>>::fromBuiltinType(VALUE value, size_t size)
  {
    using Intrinsic_T = typename detail::intrinsic_type<T>;
    using RubyType_T = typename detail::RubyType<Intrinsic_T>;

    ruby_value_type valueType = rb_type(value);
    switch (valueType)
    {
      case RUBY_T_ARRAY:
      {
        Array array(value);
        this->m_size = array.size();
        this->m_buffer = new T[this->m_size]();
        this->m_owner = true;

        detail::copyArray(array, this->m_buffer);
        break;
      }
      case RUBY_T_STRING:
      {
        // Convert bytes to number of elements. Any leftover bytes get their own element, padded with zeros.
        size_t length = RSTRING_LEN(value);
        this->m_size = length / sizeof(T);
        if (length % sizeof(T) != 0)
        {
          this->m_size++;
        }

        if constexpr (std::is_same_v<T, char>)
        {
          // Add 2 for null characters (string and wstring)
          this->m_buffer = new T[this->m_size + 2]();
        }
        else
        {
          this->m_buffer = new T[this->m_size]();
        }
        memcpy((void*)this->m_buffer, RSTRING_PTR(value), length);

        this->m_owner = true;
        break;
      }
      case RUBY_T_DATA:
      {
        if (Data_Type<Pointer<T>>::is_descendant(value))
        {
          this->m_buffer = detail::unwrap<T>(value, Data_Type<Pointer<T>>::ruby_data_type(), false);
          this->m_owner = false;
          this->m_size = size;
          break;
        }
        [[fallthrough]];
      }
      default:
      {
        if (detail::From_Ruby<detail::remove_cv_recursive_t<T>>().is_convertible(value))
        {
          // The Ruby method may return a different type - for example Ruby floats
          // are converted to double and not float - so we need a typecast.
          T data = (T)detail::protect(RubyType_T::fromRuby, value);
          this->m_size = 1;
          this->m_buffer = new T[this->m_size]();
          memcpy((void*)this->m_buffer, &data, sizeof(T));
          this->m_owner = true;
          break;
        }
        else
        {
          detail::TypeDetail<T> typeDetail;
          std::string typeName = typeDetail.name();
          throw Exception(rb_eTypeError, "wrong argument type %s (expected %s*)",
            detail::protect(rb_obj_classname, value), typeName.c_str());
        }
      }
    }
  }

  template <typename T>
  inline void Buffer<T, std::enable_if_t<!std::is_pointer_v<T> && !std::is_void_v<T>>>::fromWrappedType(VALUE value, size_t size)
  {
    using Intrinsic_T = typename detail::intrinsic_type<T>;

    switch (rb_type(value))
    {
      case RUBY_T_ARRAY:
      {
        Array array(value);
        size_t count = array.size();

        // Use operator new[] to allocate memory but not call constructors.
        size_t memsize = sizeof(T) * count;
        this->m_buffer = static_cast<T*>(operator new[](memsize));
        this->m_owner = true;
        this->m_placed = true;

        detail::From_Ruby<Intrinsic_T> fromRuby;

        // Update m_size after constructing each object so that the destructor knows which ones exist
        for (size_t i = 0; i < count; i++, this->m_size++)
        {
          // Construct objects in allocated memory using move or copy construction
          if constexpr (std::is_move_constructible_v<T>)
          {
            new (&this->m_buffer[i]) T(std::move(fromRuby.convert(array[(detail::Length_T)i].value())));
          }
          else if constexpr (std::is_copy_constructible_v<T>)
          {
            new (&this->m_buffer[i]) T(fromRuby.convert(array[i].value()));
          }
          else
          {
            detail::TypeDetail<Intrinsic_T> typeDetail;
            throw Exception(rb_eTypeError, "Cannot construct object of type %s - type is not move or copy constructible",
              typeDetail.name().c_str());
          }
        }
        break;
      }
      case RUBY_T_DATA:
      {
        if (Data_Type<Pointer<Intrinsic_T>>::is_descendant(value))
        {
          this->m_buffer = detail::unwrap<T>(value, Data_Type<Pointer<Intrinsic_T>>::ruby_data_type(), false);
          this->m_owner = false;
          this->m_size = size;
          break;
        }
        else if (Data_Type<Intrinsic_T>::is_descendant(value))
        {
          this->m_buffer = detail::unwrap<T>(value, Data_Type<Intrinsic_T>::ruby_data_type(), false);
          this->m_owner = false;
          this->m_size = size;
          break;
        }
      }
      case RUBY_T_STRING:
      {
        // This special case is a bit ugly...
        if constexpr (std::is_same_v<detail::intrinsic_type<T>, std::string>)
        {
          // FromRuby owns the converted string so we need to keep it alive until we get to the copy constructor
          // two lines down
          detail::From_Ruby<T*> fromRuby;
          T* converted = fromRuby.convert(value);
          this->m_buffer = new T[1]{ *converted };
          this->m_owner = true;
          this->m_size = 1;
          break;
        }
        [[fallthrough]];
      }
      default:
      {
        detail::TypeDetail<T> typeDetail;
        std::string typeName = typeDetail.name();
        throw Exception(rb_eTypeError, "wrong argument type %s (expected %s*)",
          detail::protect(rb_obj_classname, value), typeName.c_str());
      }
    }
  }

  template <typename T>
  inline Buffer<T, std::enable_if_t<!std::is_pointer_v<T> && !std::is_void_v<T>>>::Buffer(Buffer<T, std::enable_if_t<!std::is_pointer_v<T> && !std::is_void_v<T>>>&& other) : m_owner(other.m_owner), m_placed(other.m_placed), m_size(other.m_size), m_buffer(other.m_buffer)
  {
    other.m_buffer = nullptr;
    other.m_size = 0;
    other.m_owner = false;
  }

  template <typename T>
  inline Buffer<T, std::enable_if_t<!std::is_pointer_v<T> && !std::is_void_v<T>>>& Buffer<T, std::enable_if_t<!std::is_pointer_v<T> && !std::is_void_v<T>>>::operator=(Buffer<T, std::enable_if_t<!std::is_pointer_v<T> && !std::is_void_v<T>>>&& other)
  {
    // Swap so that other frees the memory this buffer owned
    std::swap(this->m_owner, other.m_owner);
    std::swap(this->m_placed, other.m_placed);
    std::swap(this->m_size, other.m_size);
    std::swap(this->m_buffer, other.m_buffer);

    return *this;
  }

  template <typename T>
  inline size_t Buffer<T, std::enable_if_t<!std::is_pointer_v<T> && !std::is_void_v<T>>>::size() const
  {
    return this->m_size;
  }

  template <typename T>
  inline T* Buffer<T, std::enable_if_t<!std::is_pointer_v<T> && !std::is_void_v<T>>>::ptr()
  {
    return this->m_buffer;
  }

  template <typename T>
  inline T& Buffer<T, std::enable_if_t<!std::is_pointer_v<T> && !std::is_void_v<T>>>::reference()
  {
    return *this->m_buffer;
  }

  template <typename T>
  inline T* Buffer<T, std::enable_if_t<!std::is_pointer_v<T> && !std::is_void_v<T>>>::release()
  {
    this->m_owner = false;
    return this->m_buffer;
  }

  template <typename T>
  inline bool Buffer<T, std::enable_if_t<!std::is_pointer_v<T> && !std::is_void_v<T>>>::isOwner() const
  {
    return this->m_owner;
  }

  template <typename T>
  inline void Buffer<T, std::enable_if_t<!std::is_pointer_v<T> && !std::is_void_v<T>>>::setOwner(bool value)
  {
    this->m_owner = value;
  }

  template<typename T>
  inline VALUE Buffer<T, std::enable_if_t<!std::is_pointer_v<T> && !std::is_void_v<T>>>::toString() const
  {
    detail::TypeDetail<T*> typeDetail;
    std::string description = "Buffer<type: " + typeDetail.simplifiedName() + ", size: " + std::to_string(this->m_size) + ">";

    // We can't use To_Ruby because To_Ruby depends on Buffer - ie a circular reference
    return detail::protect(rb_utf8_str_new_cstr, description.c_str());
  }

  template<typename T>
  inline VALUE Buffer<T, std::enable_if_t<!std::is_pointer_v<T> && !std::is_void_v<T>>>::bytes(size_t count) const
  {
    if (!this->m_buffer)
    {
      return Qnil;
    }
    else
    {
      detail::Length_T length = (detail::Length_T)(count * sizeof(T));
      return detail::protect(rb_str_new, (const char*)this->m_buffer, length);
    }
  }

  template<typename T>
  inline VALUE Buffer<T, std::enable_if_t<!std::is_pointer_v<T> && !std::is_void_v<T>>>::bytes() const
  {
    return this->bytes(this->m_size);
  }

  template<typename T>
  inline Array Buffer<T, std::enable_if_t<!std::is_pointer_v<T> && !std::is_void_v<T>>>::toArray(size_t count) const
  {
    if (!this->m_buffer)
    {
      return Qnil;
    }
    else if constexpr (detail::is_packable_v<detail::remove_cv_recursive_t<T>>)
    {
      // This string is only used here so it does not need to copy the buffer like bytes does
      detail::Length_T length = (detail::Length_T)(count * sizeof(T));
      VALUE string = detail::protect(rb_str_new_static, (const char*)this->m_buffer, length);
      return String(string).unpack<T>();
    }
    else
    {
      Array result;

      T* ptr = this->m_buffer;
      T* end = this->m_buffer + count;

      for (; ptr < end; ptr++)
      {
        result.push(*ptr, false);
      }
      return result;
    }
  }

  template<typename T>
  inline Array Buffer<T, std::enable_if_t<!std::is_pointer_v<T> && !std::is_void_v<T>>>::toArray() const
  {
    return this->toArray(this->m_size);
  }

  template<typename T>
  inline T& Buffer<T, std::enable_if_t<!std::is_pointer_v<T> && !std::is_void_v<T>>>::operator[](size_t index)
  {
    if (index >= this->m_size)
    {
      throw Exception(rb_eIndexError, "index %ld outside of bounds: 0..%ld", index, this->m_size);
    }

    return this->m_buffer[index];
  }

  // ----  Buffer<T*> - Builtin ------- 
  template<typename T>
  inline Buffer<T*, std::enable_if_t<!detail::is_wrapped_v<T> && !std::is_void_v<T>>>::Buffer(T** pointer) : m_buffer(pointer)
  {
  }

  template<typename T>
  inline Buffer<T*, std::enable_if_t<!detail::is_wrapped_v<T> && !std::is_void_v<T>>>::Buffer(T** pointer, size_t size) : m_size(size), m_buffer(pointer)
  {
  }

  template <typename T>
  inline Buffer<T*, std::enable_if_t<!detail::is_wrapped_v<T> && !std::is_void_v<T>>>::Buffer(VALUE value) : Buffer(value, 0)
  {
  }
 
  template <typename T>
  inline Buffer<T*, std::enable_if_t<!detail::is_wrapped_v<T> && !std::is_void_v<T>>>::Buffer(VALUE value, size_t size) : Buffer(static_cast<T**>(nullptr))
  {
    using Intrinsic_T = typename detail::intrinsic_type<T>;

    ruby_value_type valueType = rb_type(value);
    switch (valueType)
    {
      case RUBY_T_ARRAY:
      {
        Array outer(value);

        // Allocate outer buffer
        this->m_size = outer.size();
        this->m_buffer = new T*[this->m_size]();
        this->m_owner = true;

        for (size_t i = 0; i < this->m_size; i++)
        {
          // Check the inner value is also an array
          Array inner(outer[(detail::Length_T)i].value());

          if constexpr (std::is_fundamental_v<Intrinsic_T>)
          {
            // Allocate inner buffer
            this->m_buffer[i] = new T[inner.size()]();

            detail::copyArray(inner, this->m_buffer[i]);
          }
          // This is for std::string, should be a 1 length array
          else
          {
            if (inner.size() != 1)
            {
              throw Exception(rb_eTypeError, "Expected inner array size 1 for type %s* but got %ld",
                detail::TypeDetail<T>().name().c_str(), inner.size());
            }
            // Copy the value since the buffer owns it
            this->m_buffer[i] = new T[1]{ detail::From_Ruby<Intrinsic_T>().convert(inner[0].value()) };
          }
        }
        break;
      }
      case RUBY_T_DATA:
      {
        if (Data_Type<Pointer<T*>>::is_descendant(value))
        {
          this->m_buffer = detail::unwrap<T*>(value, Data_Type<Pointer<T*>>::ruby_data_type(), false);
          this->m_owner = false;
          this->m_size = size;
          break;
        }
        [[fallthrough]];
      }
      default:
      {
        detail::TypeDetail<T> typeDetail;
        std::string typeName = typeDetail.name();
        throw Exception(rb_eTypeError, "wrong argument type %s (expected %s*)",
          detail::protect(rb_obj_classname, value), typeName.c_str());
      }
    }
  }

  template <typename T>
  inline Buffer<T*, std::enable_if_t<!detail::is_wrapped_v<T> && !std::is_void_v<T>>>::~Buffer()
  {
    if (this->m_owner)
    {
      for (size_t i = 0; i < this->m_size; i++)
      {
        delete[] this->m_buffer[i];
      }

      delete[] this->m_buffer;
    }
  }

  template <typename T>
  inline Buffer<T*, std::enable_if_t<!detail::is_wrapped_v<T> && !std::is_void_v<T>>>::Buffer(Buffer<T*, std::enable_if_t<!detail::is_wrapped_v<T> && !std::is_void_v<T>>>&& other) : m_owner(other.m_owner), m_size(other.m_size),
                                                  m_buffer(other.m_buffer)
  {
    other.m_buffer = nullptr;
    other.m_size = 0;
    other.m_owner = false;
  }

  template <typename T>
  inline Buffer<T*, std::enable_if_t<!detail::is_wrapped_v<T> && !std::is_void_v<T>>>& Buffer<T*, std::enable_if_t<!detail::is_wrapped_v<T> && !std::is_void_v<T>>>::operator=(Buffer<T*, std::enable_if_t<!detail::is_wrapped_v<T> && !std::is_void_v<T>>>&& other)
  {
    // Swap so that other frees the memory this buffer owned
    std::swap(this->m_owner, other.m_owner);
    std::swap(this->m_size, other.m_size);
    std::swap(this->m_buffer, other.m_buffer);

    return *this;
  }

  template <typename T>
  inline T* Buffer<T*, std::enable_if_t<!detail::is_wrapped_v<T> && !std::is_void_v<T>>>::operator[](size_t index)
  {
    // A buffer created from a pointer without a size has a size of zero. Its real size is unknown, so it can't be checked.
    bool sizeKnown = this->m_size > 0 || this->m_owner;
    if (sizeKnown && index >= this->m_size)
    {
      throw Exception(rb_eIndexError, "index %ld outside of bounds: 0..%ld", index, this->m_size);
    }
    return this->m_buffer[index];
  }

  template <typename T>
  inline size_t Buffer<T*, std::enable_if_t<!detail::is_wrapped_v<T> && !std::is_void_v<T>>>::size() const
  {
    return this->m_size;
  }

  template <typename T>
  inline T** Buffer<T*, std::enable_if_t<!detail::is_wrapped_v<T> && !std::is_void_v<T>>>::ptr()
  {
    return this->m_buffer;
  }

  template <typename T>
  inline T** Buffer<T*, std::enable_if_t<!detail::is_wrapped_v<T> && !std::is_void_v<T>>>::release()
  {
    this->m_owner = false;
    return this->m_buffer;
  }

  template <typename T>
  inline bool Buffer<T*, std::enable_if_t<!detail::is_wrapped_v<T> && !std::is_void_v<T>>>::isOwner() const
  {
    return this->m_owner;
  }

  template <typename T>
  inline void Buffer<T*, std::enable_if_t<!detail::is_wrapped_v<T> && !std::is_void_v<T>>>::setOwner(bool value)
  {
    this->m_owner = value;
  }

  template<typename T>
  inline VALUE Buffer<T*, std::enable_if_t<!detail::is_wrapped_v<T> && !std::is_void_v<T>>>::toString() const
  {
    detail::TypeDetail<T*> typeDetail;
    std::string description = "Buffer<type: " + typeDetail.simplifiedName() + ", size: " + std::to_string(this->m_size) + ">";

    // We can't use To_Ruby because To_Ruby depends on Buffer - ie a circular reference
    return detail::protect(rb_utf8_str_new_cstr, description.c_str());
  }

  template<typename T>
  inline VALUE Buffer<T*, std::enable_if_t<!detail::is_wrapped_v<T> && !std::is_void_v<T>>>::bytes(size_t count) const
  {
    if (!this->m_buffer)
    {
      return Qnil;
    }
    else
    {
      // These are the pointers and not what they point to, because its size is unknown
      detail::Length_T length = (detail::Length_T)(count * sizeof(T*));
      return detail::protect(rb_str_new, (const char*)this->m_buffer, length);
    }
  }

  template<typename T>
  inline VALUE Buffer<T*, std::enable_if_t<!detail::is_wrapped_v<T> && !std::is_void_v<T>>>::bytes() const
  {
    return this->bytes(this->m_size);
  }

  template<typename T>
  inline Array Buffer<T*, std::enable_if_t<!detail::is_wrapped_v<T> && !std::is_void_v<T>>>::toArray(size_t count) const
  {
    if (!this->m_buffer)
    {
      return Qnil;
    }
    else
    {
      Array result;

      T** ptr = this->m_buffer;
      T** end = this->m_buffer + count;

      for (; ptr < end; ptr++)
      {
        Buffer<T> buffer(*ptr);
        result.push(std::move(buffer), true);
      }
      return result;
    }
  }

  template<typename T>
  inline Array Buffer<T*, std::enable_if_t<!detail::is_wrapped_v<T> && !std::is_void_v<T>>>::toArray() const
  {
    return this->toArray(this->m_size);
  }

  // ----  Buffer<T*> - Wrapped ------- 
  template<typename T>
  inline Buffer<T*, std::enable_if_t<detail::is_wrapped_v<T>>>::Buffer(T** pointer) : m_buffer(pointer)
  {
  }

  template<typename T>
  inline Buffer<T*, std::enable_if_t<detail::is_wrapped_v<T>>>::Buffer(T** pointer, size_t size) : m_size(size), m_buffer(pointer)
  {
  }

  template <typename T>
  inline Buffer<T*, std::enable_if_t<detail::is_wrapped_v<T>>>::Buffer(VALUE value) : Buffer(value, 0)
  {
  }
  
  template <typename T>
  inline Buffer<T*, std::enable_if_t<detail::is_wrapped_v<T>>>::Buffer(VALUE value, size_t size) : Buffer(static_cast<T**>(nullptr))
  {
    ruby_value_type valueType = rb_type(value);
    switch (valueType)
    {
      case RUBY_T_ARRAY:
      {
        Array array(value);
        this->m_size = array.size();
        this->m_buffer = new T * [this->m_size]();
        this->m_owner = true;

        detail::From_Ruby<T*> fromRuby;

        for (size_t i = 0; i < this->m_size; i++)
        {
          this->m_buffer[i] = fromRuby.convert(array[(detail::Length_T)i].value());
        }
        break;
      }
      case RUBY_T_DATA:
      {
        if (Data_Type<Pointer<T*>>::is_descendant(value))
        {
          this->m_buffer = detail::unwrap<T*>(value, Data_Type<Pointer<T*>>::ruby_data_type(), false);
          this->m_owner = false;
          this->m_size = size;
          break;
        }
      }
      default:
      {
        detail::TypeDetail<T> typeDetail;
        std::string typeName = typeDetail.name();
        throw Exception(rb_eTypeError, "wrong argument type %s (expected %s*)",
          detail::protect(rb_obj_classname, value), typeName.c_str());
      }
    }
  }

  template <typename T>
  inline Buffer<T*, std::enable_if_t<detail::is_wrapped_v<T>>>::~Buffer()
  {
    if (this->m_owner)
    {
      delete[] this->m_buffer;
    }
  }

  template <typename T>
  inline Buffer<T*, std::enable_if_t<detail::is_wrapped_v<T>>>::Buffer(Buffer<T*, std::enable_if_t<detail::is_wrapped_v<T>>>&& other) : m_owner(other.m_owner), m_size(other.m_size),
    m_buffer(other.m_buffer)
  {
    other.m_buffer = nullptr;
    other.m_size = 0;
    other.m_owner = false;
  }

  template <typename T>
  inline Buffer<T*, std::enable_if_t<detail::is_wrapped_v<T>>>& Buffer<T*, std::enable_if_t<detail::is_wrapped_v<T>>>::operator=(Buffer<T*, std::enable_if_t<detail::is_wrapped_v<T>>>&& other)
  {
    // Swap so that other frees the memory this buffer owned
    std::swap(this->m_owner, other.m_owner);
    std::swap(this->m_size, other.m_size);
    std::swap(this->m_buffer, other.m_buffer);

    return *this;
  }

  template <typename T>
  inline T* Buffer<T*, std::enable_if_t<detail::is_wrapped_v<T>>>::operator[](size_t index)
  {
    if (index >= this->m_size)
    {
      throw Exception(rb_eIndexError, "index %ld outside of bounds: 0..%ld", index, this->m_size);
    }
    return this->m_buffer[index];
  }

  template <typename T>
  inline size_t Buffer<T*, std::enable_if_t<detail::is_wrapped_v<T>>>::size() const
  {
    return this->m_size;
  }

  template <typename T>
  inline T** Buffer<T*, std::enable_if_t<detail::is_wrapped_v<T>>>::ptr()
  {
    return this->m_buffer;
  }

  template <typename T>
  inline T** Buffer<T*, std::enable_if_t<detail::is_wrapped_v<T>>>::release()
  {
    this->m_owner = false;
    return this->m_buffer;
  }

  template <typename T>
  inline bool Buffer<T*, std::enable_if_t<detail::is_wrapped_v<T>>>::isOwner() const
  {
    return this->m_owner;
  }

  template <typename T>
  inline void Buffer<T*, std::enable_if_t<detail::is_wrapped_v<T>>>::setOwner(bool value)
  {
    this->m_owner = value;
  }

  template<typename T>
  inline VALUE Buffer<T*, std::enable_if_t<detail::is_wrapped_v<T>>>::toString() const
  {
    detail::TypeDetail<T*> typeDetail;
    std::string description = "Buffer<type: " + typeDetail.simplifiedName() + ", size: " + std::to_string(this->m_size) + ">";

    // We can't use To_Ruby because To_Ruby depends on Buffer - ie a circular reference
    return detail::protect(rb_utf8_str_new_cstr, description.c_str());
  }

  template<typename T>
  inline VALUE Buffer<T*, std::enable_if_t<detail::is_wrapped_v<T>>>::bytes(size_t count) const
  {
    if (!this->m_buffer)
    {
      return Qnil;
    }
    else
    {
      // These are the pointers and not what they point to, because its size is unknown
      detail::Length_T length = (detail::Length_T)(count * sizeof(T*));
      return detail::protect(rb_str_new, (const char*)this->m_buffer, length);
    }
  }

  template<typename T>
  inline VALUE Buffer<T*, std::enable_if_t<detail::is_wrapped_v<T>>>::bytes() const
  {
    return this->bytes(this->m_size);
  }

  template<typename T>
  inline Array Buffer<T*, std::enable_if_t<detail::is_wrapped_v<T>>>::toArray(size_t count) const
  {
    if (!this->m_buffer)
    {
      return Qnil;
    }
    else
    {
      Array result;

      T** ptr = this->m_buffer;
      T** end = this->m_buffer + count;

      for (; ptr < end; ptr++)
      {
        result.push(*ptr, false);
      }
      return result;
    }
  }

  template<typename T>
  inline Array Buffer<T*, std::enable_if_t<detail::is_wrapped_v<T>>>::toArray() const
  {
    return this->toArray(this->m_size);
  }

  // ----  Buffer<void> ------- 
  template<typename T>
  inline Buffer<T, std::enable_if_t<std::is_void_v<T>>>::Buffer(VALUE value) : Buffer(value, 0)
  {
  }
  
  template<typename T>
  inline Buffer<T, std::enable_if_t<std::is_void_v<T>>>::Buffer(VALUE value, size_t)
  {
    ruby_value_type valueType = rb_type(value);

    switch (valueType)
    {
      case RUBY_T_STRING:
      {
        this->m_size = RSTRING_LEN(value);
        this->m_buffer = ::operator new(this->m_size);
        memcpy((void*)this->m_buffer, RSTRING_PTR(value), this->m_size);

        this->m_owner = true;
        break;
      }
      default:
      {
        detail::TypeDetail<T> typeDetail;
        std::string typeName = typeDetail.name();
        throw Exception(rb_eTypeError, "wrong argument type %s (expected %s*)",
          detail::protect(rb_obj_classname, value), typeName.c_str());
      }
    }
  }

  template<typename T>
  inline Buffer<T, std::enable_if_t<std::is_void_v<T>>>::Buffer(T* pointer) : m_buffer(pointer)
  {
  }

  template<typename T>
  inline Buffer<T, std::enable_if_t<std::is_void_v<T>>>::Buffer(Buffer<T, std::enable_if_t<std::is_void_v<T>>>&& other) : m_owner(other.m_owner), m_size(other.m_size), m_buffer(other.m_buffer)
  {
    other.m_buffer = nullptr;
    other.m_size = 0;
    other.m_owner = false;
  }

  template<typename T>
  inline Buffer<T, std::enable_if_t<std::is_void_v<T>>>::~Buffer()
  {
    if (this->m_owner)
    {
      ::operator delete(this->m_buffer);
    }
  }

  template<typename T>
  inline Buffer<T, std::enable_if_t<std::is_void_v<T>>>& Buffer<T, std::enable_if_t<std::is_void_v<T>>>::operator=(Buffer<T, std::enable_if_t<std::is_void_v<T>>>&& other)
  {
    // Swap so that other frees the memory this buffer owned
    std::swap(this->m_owner, other.m_owner);
    std::swap(this->m_size, other.m_size);
    std::swap(this->m_buffer, other.m_buffer);

    return *this;
  }

  template<typename T>
  inline size_t Buffer<T, std::enable_if_t<std::is_void_v<T>>>::size() const
  {
    return this->m_size;
  }

  template<typename T>
  inline T* Buffer<T, std::enable_if_t<std::is_void_v<T>>>::ptr()
  {
    return this->m_buffer;
  }

  template <typename T>
  inline T* Buffer<T, std::enable_if_t<std::is_void_v<T>>>::release()
  {
    this->m_owner = false;
    return this->m_buffer;
  }

  template<typename T>
  inline VALUE Buffer<T, std::enable_if_t<std::is_void_v<T>>>::bytes(size_t count) const
  {
    if (!this->m_buffer)
    {
      return Qnil;
    }
    else
    {
      return detail::protect(rb_usascii_str_new, (const char*)this->m_buffer, (detail::Length_T)count);
    }
  }

  template<typename T>
  inline VALUE Buffer<T, std::enable_if_t<std::is_void_v<T>>>::bytes() const
  {
    return this->bytes(this->m_size);
  }

  // ----  Buffer<void*> -------
  template<typename T>
  inline Buffer<T*, std::enable_if_t<std::is_void_v<T>>>::Buffer(T** pointer) : m_buffer(pointer)
  {
  }

  template<typename T>
  inline Buffer<T*, std::enable_if_t<std::is_void_v<T>>>::Buffer(T** pointer, size_t size) : m_size(size), m_buffer(pointer)
  {
  }

  template<typename T>
  inline Buffer<T*, std::enable_if_t<std::is_void_v<T>>>::Buffer(Buffer<T*, std::enable_if_t<std::is_void_v<T>>>&& other) : m_owner(other.m_owner), m_size(other.m_size), m_buffer(other.m_buffer)
  {
    other.m_buffer = nullptr;
    other.m_size = 0;
    other.m_owner = false;
  }

  template<typename T>
  inline Buffer<T*, std::enable_if_t<std::is_void_v<T>>>& Buffer<T*, std::enable_if_t<std::is_void_v<T>>>::operator=(Buffer<T*, std::enable_if_t<std::is_void_v<T>>>&& other)
  {
    this->m_buffer = other.m_buffer;
    this->m_size = other.m_size;
    this->m_owner = other.m_owner;
    other.m_buffer = nullptr;
    other.m_size = 0;
    other.m_owner = false;

    return *this;
  }

  template<typename T>
  inline size_t Buffer<T*, std::enable_if_t<std::is_void_v<T>>>::size() const
  {
    return this->m_size;
  }

  template<typename T>
  inline T** Buffer<T*, std::enable_if_t<std::is_void_v<T>>>::ptr()
  {
    return this->m_buffer;
  }

  template <typename T>
  inline T** Buffer<T*, std::enable_if_t<std::is_void_v<T>>>::release()
  {
    this->m_owner = false;
    return this->m_buffer;
  }

  // ------  define_buffer ----------
  template<typename T>
  inline Data_Type<Buffer<T>> define_buffer(std::string klassName)
  {
    using Buffer_T = Buffer<T>;
    using Data_Type_T = Data_Type<Buffer_T>;

    if (klassName.empty())
    {
      detail::TypeDetail<Buffer_T> typeDetail;
      klassName = typeDetail.rubyName();
    }

    Module rb_mRice = define_module("Rice");

    if (Data_Type_T::check_defined(klassName, rb_mRice))
    {
      return Data_Type_T();
    }

    if constexpr (std::is_void_v<T>)
    {
      return define_class_under<Buffer_T>(rb_mRice, klassName).
        define_constructor(Constructor<Buffer_T, VALUE>(), Arg("value").setValue().keepAlive()).
        define_constructor(Constructor<Buffer_T, VALUE, size_t>(), Arg("value").setValue().keepAlive(), Arg("size")).
        define_method("size", &Buffer_T::size).
        template define_method<VALUE(Buffer_T::*)(size_t) const>("bytes", &Buffer_T::bytes, Return().setValue()).
        template define_method<VALUE(Buffer_T::*)() const>("bytes", &Buffer_T::bytes, Return().setValue()).
        define_method("data", &Buffer_T::ptr, ReturnBuffer().keepAlive()).
        define_method("release", &Buffer_T::release, ReturnBuffer());
    }
    // void* - minimal wrapper, no Ruby array conversion support
    else if constexpr (std::is_void_v<detail::intrinsic_type<T>>)
    {
      return define_class_under<Buffer_T>(rb_mRice, klassName).
        define_method("size", &Buffer_T::size).
        define_method("data", &Buffer_T::ptr, ReturnBuffer().keepAlive()).
        define_method("release", &Buffer_T::release, ReturnBuffer());
    }
    else
    {
      // Arrays of fundamental types do not use the buffer's memory
      Return toArrayReturn;
      toArrayReturn.setValue();
      if constexpr (!std::is_fundamental_v<T>)
      {
        toArrayReturn.keepAlive();
      }

      Data_Type<Buffer_T> klass = define_class_under<Buffer_T>(rb_mRice, klassName).
        define_constructor(Constructor<Buffer_T, VALUE>(), Arg("value").setValue().keepAlive()).
        define_constructor(Constructor<Buffer_T, VALUE, size_t>(), Arg("value").setValue().keepAlive(), Arg("size")).
        define_method("size", &Buffer_T::size).
        template define_method<VALUE(Buffer_T::*)() const>("to_s", &Buffer_T::toString, Return().setValue()).
        template define_method<VALUE(Buffer_T::*)(size_t) const>("bytes", &Buffer_T::bytes, Return().setValue()).
        template define_method<VALUE(Buffer_T::*)() const>("bytes", &Buffer_T::bytes, Return().setValue()).
        template define_method<Array(Buffer_T::*)(size_t) const>("to_ary", &Buffer_T::toArray, toArrayReturn).
        template define_method<Array(Buffer_T::*)() const>("to_ary", &Buffer_T::toArray, toArrayReturn).
        define_method("[]", &Buffer_T::operator[], Arg("index"), Return().keepAlive()).
        define_method("data", &Buffer_T::ptr, ReturnBuffer().keepAlive()).
        define_method("release", &Buffer_T::release, ReturnBuffer());

      if constexpr (detail::is_complete_v<detail::intrinsic_type<T>>)
      {
        if constexpr (!std::is_pointer_v<T> && !std::is_void_v<T> && !std::is_const_v<T> && std::is_copy_assignable_v<T>)
        {
          klass.define_method("[]=", [](Buffer_T& self, size_t index, T& value) -> void
          {
            self[index] = value;
          });
        }
        else if constexpr (std::is_pointer_v<T> && !std::is_const_v<std::remove_pointer_t<T>> && std::is_copy_assignable_v<std::remove_pointer_t<T>>)
        {
          klass.define_method("[]=", [](Buffer_T& self, size_t index, T value) -> void
          {
            *self[index] = *value;
          });
        }
      }

      return klass;
    }
  }
}

namespace Rice::detail
{
  template<typename T>
  struct Type<Buffer<T>>
  {
    static bool verify()
    {
      detail::verifyType<T>();
      define_buffer<T>();
      return true;
    }
  };
}
