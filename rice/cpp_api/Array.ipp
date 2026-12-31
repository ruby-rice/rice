#ifndef Rice__Array__ipp_
#define Rice__Array__ipp_

namespace Rice
{
  inline Array::Array() : Object(detail::protect(rb_ary_new))
  {
  }

  inline Array::Array(detail::Length_T capacity) : Object(detail::protect(rb_ary_new_capa, capacity))
  {
  }

  inline Array::Array(Object v) : Object(v)
  {
    detail::protect(rb_check_type, this->value(), T_ARRAY);
  }

  inline Array::Array(VALUE v) : Object(v)
  {
    detail::protect(rb_check_type, this->value(), T_ARRAY);
  }

  template<typename Iter_T>
  inline Array::Array(Iter_T it, Iter_T end) : Object(detail::protect(rb_ary_new))
  {
    for (; it != end; ++it)
    {
      push(*it, false);
    }
  }

  template<typename T, long n>
  inline Array::Array(T (&a)[n]) : Object(detail::protect(rb_ary_new))
  {
    for (long j = 0; j < n; ++j)
    {
      push(a[j], false);
    }
  }

  inline detail::Length_T Array::size() const
  {
    return RARRAY_LEN(this->value());
  }

  inline String Array::join(const char* separator)
  {
    return this->call("join", separator);
  }

  template<typename T>
  String Array::pack()
  {
    // Use .c_str so that the stl.hpp header is not required
    return this->call("pack", detail::RubyType<T>::packTemplate.c_str());
  }

  inline Object Array::operator[](detail::Length_T index) const
  {
    return detail::protect(rb_ary_entry, value(), position_of(index));
  }

  inline Array::Proxy Array::operator[](detail::Length_T index)
  {
    return Proxy(*this, position_of(index));
  }

  template<typename T>
  inline Object Array::push(T&& obj, bool takeOwnership)
  {
    Return returnInfo;
    if (takeOwnership)
    {
      returnInfo.takeOwnership();
    }

    detail::To_Ruby<detail::remove_cv_recursive_t<T>> toRuby(&returnInfo);
    return detail::protect(rb_ary_push, value(), toRuby.convert(std::forward<T>(obj)));
  }

  inline Object Array::pop()
  {
    return detail::protect(rb_ary_pop, value());
  }

  template<typename T>
  inline Object Array::unshift(T const& obj)
  {
    return detail::protect(rb_ary_unshift, value(), detail::To_Ruby<detail::remove_cv_recursive_t<T>>().convert(obj));
  }

  inline Object Array::shift()
  {
    return detail::protect(rb_ary_shift, value());
  }

  inline detail::Length_T Array::position_of(detail::Length_T index) const
  {
    if (index < 0)
    {
      return size() + index;
    }
    else
    {
      return index;
    }
  }

  template<typename T>
  std::vector<T> Array::to_vector()
  {
    std::vector<T> result;

    detail::Length_T size = this->size();
    result.reserve(size);

    detail::From_Ruby<T> fromRuby;
    for (detail::Length_T i = 0; i < size; i++)
    {
      VALUE element = detail::protect(rb_ary_entry, this->value(), i);
      result.push_back(fromRuby.convert(element));
    }

    return result;
  }

  inline Array::Proxy::Proxy(Array array, detail::Length_T index)
    : Object(detail::protect(rb_ary_entry, array.value(), index))
    , array_(array)
    , index_(index)
  {
  }

  template<typename T>
  Object Array::Proxy::operator=(T const& value)
  {
    Object o = detail::To_Ruby<detail::remove_cv_recursive_t<T>>().convert(value);
    detail::protect(rb_ary_store, array_.value(), index_, o.value());
    this->set_value(o.value());
    return o;
  }

  inline Object Array::Proxy::operator=(Proxy const& other)
  {
    // This does not replace this Proxy. It calls the templated operator= above with an
    // Object, which stores the other element's value in the Array at this Proxy's index.
    return *this = Object(other.value());
  }

  template<typename Array_Ptr_T, typename Value_T>
  inline Array::Iterator<Array_Ptr_T, Value_T>::Iterator(Array_Ptr_T array, detail::Length_T index) :
    array_(array), index_(index)
  {
  }

  template<typename Array_Ptr_T, typename Value_T>
  template<typename Array_Ptr_T_, typename Value_T_>
  inline
    Array::Iterator<Array_Ptr_T, Value_T>::Iterator(Iterator<Array_Ptr_T_, Value_T_> const& rhs) :
      array_(rhs.array()) , index_(rhs.index()), tmp_()
  {
  }

  template<typename Array_Ptr_T, typename Value_T>
  template<typename Array_Ptr_T_, typename Value_T_>
  inline Array::Iterator<Array_Ptr_T, Value_T>& Array::Iterator<Array_Ptr_T, Value_T>::operator=(Iterator<Array_Ptr_T_, Value_T_> const& rhs)
  {
    array_ = rhs.array_;
    index_ = rhs.index_;
    return *this;
  }

  template<typename Array_Ptr_T, typename Value_T>
  inline Array::Iterator<Array_Ptr_T, Value_T>& Array::Iterator<Array_Ptr_T, Value_T>::operator++()
  {
    ++index_;
    return *this;
  }

  template<typename Array_Ptr_T, typename Value_T>
  inline Array::Iterator<Array_Ptr_T, Value_T> Array::Iterator<Array_Ptr_T, Value_T>::operator++(int)
  {
    Iterator copy(*this);
    ++(*this);
    return copy;
  }

  template<typename Array_Ptr_T, typename Value_T>
  inline Value_T Array::Iterator<Array_Ptr_T, Value_T>::operator*() const
  {
    return (*array_)[index_];
  }

  template<typename Array_Ptr_T, typename Value_T>
  inline Object* Array::Iterator<Array_Ptr_T, Value_T>::operator->()
  {
    tmp_ = Object((*array_)[index_]);
    return &tmp_;
  }

  template<typename Array_Ptr_T, typename Value_T>
  template<typename Array_Ptr_T_, typename Value_T_>
  inline bool Array::Iterator<Array_Ptr_T, Value_T>::operator==(Iterator<Array_Ptr_T_, Value_T_> const& rhs) const
  {
    return array_->value() == rhs.array_->value() && index_ == rhs.index_;
  }

  template<typename Array_Ptr_T, typename Value_T>
  template<typename Array_Ptr_T_, typename Value_T_>
  inline bool Array::Iterator<Array_Ptr_T, Value_T>::operator!=(Iterator<Array_Ptr_T_, Value_T_> const& rhs) const
  {
    return !(*this == rhs);
  }

  template<typename Array_Ptr_T, typename Value_T>
  template<typename Array_Ptr_T_, typename Value_T_>
  inline bool Array::Iterator<Array_Ptr_T, Value_T>::operator<(Iterator<Array_Ptr_T_, Value_T_> const& rhs) const
  {
    return index_ < rhs.index_;
  }

  template<typename Array_Ptr_T, typename Value_T>
  template<typename Array_Ptr_T_, typename Value_T_>
  inline bool Array::Iterator<Array_Ptr_T, Value_T>::operator>(Iterator<Array_Ptr_T_, Value_T_> const& rhs) const
  {
    return index_ > rhs.index_;
  }

  template<typename Array_Ptr_T, typename Value_T>
  template<typename Array_Ptr_T_, typename Value_T_>
  inline bool Array::Iterator<Array_Ptr_T, Value_T>::operator<=(Iterator<Array_Ptr_T_, Value_T_> const& rhs) const
  {
    return index_ <= rhs.index_;
  }

  template<typename Array_Ptr_T, typename Value_T>
  template<typename Array_Ptr_T_, typename Value_T_>
  inline bool Array::Iterator<Array_Ptr_T, Value_T>::operator>=(Iterator<Array_Ptr_T_, Value_T_> const& rhs) const
  {
    return index_ >= rhs.index_;
  }

  // Bidirectional iterator operations
  template<typename Array_Ptr_T, typename Value_T>
  inline Array::Iterator<Array_Ptr_T, Value_T>& Array::Iterator<Array_Ptr_T, Value_T>::operator--()
  {
    --index_;
    return *this;
  }

  template<typename Array_Ptr_T, typename Value_T>
  inline Array::Iterator<Array_Ptr_T, Value_T> Array::Iterator<Array_Ptr_T, Value_T>::operator--(int)
  {
    Iterator copy(*this);
    --(*this);
    return copy;
  }

  // Random access iterator operations
  template<typename Array_Ptr_T, typename Value_T>
  inline Array::Iterator<Array_Ptr_T, Value_T>& Array::Iterator<Array_Ptr_T, Value_T>::operator+=(difference_type n)
  {
    index_ += n;
    return *this;
  }

  template<typename Array_Ptr_T, typename Value_T>
  inline Array::Iterator<Array_Ptr_T, Value_T>& Array::Iterator<Array_Ptr_T, Value_T>::operator-=(difference_type n)
  {
    index_ -= n;
    return *this;
  }

  template<typename Array_Ptr_T, typename Value_T>
  inline Array::Iterator<Array_Ptr_T, Value_T> Array::Iterator<Array_Ptr_T, Value_T>::operator+(difference_type n) const
  {
    return Iterator(array_, index_ + n);
  }

  template<typename Array_Ptr_T, typename Value_T>
  inline Array::Iterator<Array_Ptr_T, Value_T> Array::Iterator<Array_Ptr_T, Value_T>::operator-(difference_type n) const
  {
    return Iterator(array_, index_ - n);
  }

  template<typename Array_Ptr_T, typename Value_T>
  inline typename Array::Iterator<Array_Ptr_T, Value_T>::difference_type
  Array::Iterator<Array_Ptr_T, Value_T>::operator-(Iterator const& rhs) const
  {
    return index_ - rhs.index_;
  }

  template<typename Array_Ptr_T, typename Value_T>
  inline Value_T Array::Iterator<Array_Ptr_T, Value_T>::operator[](difference_type n) const
  {
    return (*array_)[index_ + n];
  }

  // Non-member operator+ (allows n + iterator syntax)
  template<typename Array_Ptr_T, typename Value_T>
  inline Array::Iterator<Array_Ptr_T, Value_T> operator+(
    detail::Length_T n,
    Array::Iterator<Array_Ptr_T, Value_T> const& it)
  {
    return it + n;
  }

  template<typename Array_Ptr_T, typename Value_T>
  Array_Ptr_T Array::Iterator<Array_Ptr_T, Value_T>::array() const
  {
    return array_;
  }

  template<typename Array_Ptr_T, typename Value_T>
  detail::Length_T Array::Iterator<Array_Ptr_T, Value_T>::index() const
  {
    return index_;
  }

  inline Array::iterator Array::begin()
  {
    return iterator(this, 0);
  }

  inline Array::const_iterator Array::begin() const
  {
    return const_iterator(this, 0);
  }

  inline Array::iterator Array::end()
  {
    return iterator(this, size());
  }

  inline Array::const_iterator Array::end() const
  {
    return const_iterator(this, size());
  }
}

namespace Rice::detail
{
  template<>
  struct Type<Array>
  {
    static bool verify()
    {
      return true;
    }

    static VALUE rubyKlass()
    {
      return rb_cArray;
    }
  };

  template<>
  class To_Ruby<Array>
  {
  public:
    To_Ruby() = default;

    explicit To_Ruby(Arg* arg) : arg_(arg)
    {
    }

    VALUE convert(Array const& x)
    {
      return x.value();
    }

  private:
    Arg* arg_ = nullptr;
  };

  template<>
  class To_Ruby<Array&>
  {
  public:
    To_Ruby() = default;

    explicit To_Ruby(Arg* arg) : arg_(arg)
    {
    }

    VALUE convert(Array const& x)
    {
      return x.value();
    }

  private:
    Arg* arg_ = nullptr;
  };

  template<>
  class To_Ruby<Array*>
  {
  public:
    To_Ruby() = default;

    explicit To_Ruby(Arg* arg) : arg_(arg)
    {
    }

    VALUE convert(Array const* x)
    {
      return x->value();
    }

  private:
    Arg* arg_ = nullptr;
  };

  template<>
  class To_Ruby<Array::Proxy>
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

  template<>
  class From_Ruby<Array>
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
        case RUBY_T_ARRAY:
          return Convertible::Exact;
          break;
        default:
          return Convertible::None;
      }
    }

    Array convert(VALUE value)
    {
      return Array(value);
    }

  private:
    Arg* arg_ = nullptr;
  };
}
#endif // Rice__Array__ipp_
