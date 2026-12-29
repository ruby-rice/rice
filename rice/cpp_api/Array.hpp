#ifndef Rice__Array__hpp_
#define Rice__Array__hpp_

#include <iterator>
#include <memory>

namespace Rice
{
  //! A wrapper for the ruby Array class.
  /*! This class provides a C++-style interface to ruby's Array class and
   *  its associated rb_ary_* functions.
   *  Example:
   *  \code
   *    Array a;
   *    a.push(String("some string"), false);
   *    a.push(42, false);
   *  \endcode
   */
  class Array
    : public Object
  {
  public:
    //! Construct a new array
    Array();

    //! Construct a new array with specified size
    Array(detail::Length_T capacity);

    //! Wrap an existing array
    /*! \param v a ruby object, which must be of type T_ARRAY.
     */
    Array(Object v);

    //! Wrap an existing array
    /*! \param v a ruby object, which must be of type T_ARRAY.
     */
    Array(VALUE v);

    //! Construct an array from a sequence.
    /*! \param begin an iterator to the beginning of the sequence.
     *  \param end an iterator to the end of the sequence.
     */
    template<typename Iter_T>
    Array(Iter_T begin, Iter_T end);

    //! Construct an Array from a C array.
    /*! \param a a C array of type T and size n.
     */
    template<typename T, long n>
    Array(T (&a)[n]);

  public:
    //! Return the size of the array.
    detail::Length_T size() const;

    //! Return the element at the given index.
    /*! \param index The index of the desired element.  The index may be
     *  negative, to indicate an offset from the end of the array.  If the
     *  index is out of bounds, this function has undefined behavior.
     *  \return the element at the given index.
     */
    Object operator[](detail::Length_T index) const;

    //! Converts a Ruby Array into a C++ array where the elements are
    //! contiguous. This is similar to a std::vector, but instead a
    //! std::unique_ptr<T> is returned. This allows the calling code to
    //! pass ownership to its callers if needed (for exmaple, From_Ruby<T>#convert)
    //! Note this method is designed convenience, not for speed or efficieny.
    //! C++ APIs that take large chunks of memory should not be passed Ruby Arrrays.
    //! \return std::unique_ptr that is owned by the caller.
    template<typename T>
    String pack();

    // Join elements together
    String join(const char* separator);

  private:
    //! A helper class so array[index]=value can work.
    class Proxy;

  public:
    //! Return a reference to the element at the given index.
    /*! \param index The index of the desired element.  The index may be
     *  negative, to indicate an offset from the end of the array.  If the
     *  index is out of bounds, this function has undefined behavior.
     *  \return the element at the given index.
     */
    Proxy operator[](detail::Length_T index);

    //! Push an element onto the end of the array
    /*! \param v an object to push onto the array.
     *  \return the object which was pushed onto the array.
     */
    template<typename T>
    Object push(T&& obj, bool takeOwnership = false);

    //! Pop an element from the end of the array
    /*! \return the object which was popped from the array, or Qnil if
     *  the array was empty.
     */
    Object pop();

    //! Unshift an element onto the beginning of the array
    /*! \param v an object to unshift onto the array.
     *  \return the object which was unshifted onto the array.
     */
    template<typename T>
    Object unshift(T const& obj);

    //! Shift an element from the beginning of the array
    /*! \return the object which was shifted from the array.
     */
    Object shift();

  private:
    template<typename Array_Ptr_T, typename Value_T>
    class Iterator;

    // Friend declaration for non-member operator+
    template<typename Array_Ptr_T, typename Value_T>
    friend Iterator<Array_Ptr_T, Value_T> operator+(
      detail::Length_T n,
      Iterator<Array_Ptr_T, Value_T> const& it);

    detail::Length_T position_of(detail::Length_T index) const;

  public:
    //! An iterator.
    typedef Iterator<Array*, Proxy> iterator;

    //! A const iterator.
    typedef Iterator<Array const*, Object> const_iterator;

    //! Return an iterator to the beginning of the array.
    iterator begin();

    //! Return a const iterator to the beginning of the array.
    const_iterator begin() const;

    //! Return an iterator to the end of the array.
    iterator end();

    //! Return a const iterator to the end of the array.
    const_iterator end() const;

    //! Return the content of the array as a std::vector
    template<typename T>
    std::vector<T> to_vector();
  };

  //! A helper class so array[index]=value can work.
  /*! A Proxy is an Object that holds the value the element had when the Proxy was
   *  created. Assigning to a Proxy updates both the Array and the Proxy.
   */
  class Array::Proxy : public Object
  {
  public:
    //! Construct a new Proxy
    Proxy(Array array, detail::Length_T index);

    //! Copy constructor. The new Proxy refers to the same element.
    Proxy(Proxy const& other) = default;

    //! Assignment operator.
    template<typename T>
    Object operator=(T const& value);

    //! Assign the value that another Proxy holds.
    Object operator=(Proxy const& other);

    //! Swap the elements that two Proxies refer to. Used by STL algorithms.
    friend void swap(Proxy lhs, Proxy rhs)
    {
      Object temp(lhs.value());
      lhs = rhs;
      rhs = temp;
    }

  private:
    Array array_;
    detail::Length_T index_;
  };

  //! A random-access iterator for Array.
  template<typename Array_Ptr_T, typename Value_T>
  class Array::Iterator
  {
  public:
    using iterator_category = std::random_access_iterator_tag;
    using value_type = Object;
    using difference_type = detail::Length_T;
    using pointer = Object*;
    using reference = Value_T;

    Iterator(Array_Ptr_T array, detail::Length_T index);

    template<typename Array_Ptr_T_, typename Value_T_>
    Iterator(Iterator<Array_Ptr_T_, Value_T_> const& rhs);

    template<typename Array_Ptr_T_, typename Value_T_>
    Iterator& operator=(Iterator<Array_Ptr_T_, Value_T_> const& rhs);

    // Forward iterator operations
    Iterator& operator++();
    Iterator operator++(int);
    Value_T operator*() const;
    Object* operator->();

    // Bidirectional iterator operations
    Iterator& operator--();
    Iterator operator--(int);

    // Random access iterator operations
    Iterator& operator+=(difference_type n);
    Iterator& operator-=(difference_type n);
    Iterator operator+(difference_type n) const;
    Iterator operator-(difference_type n) const;
    difference_type operator-(Iterator const& rhs) const;
    Value_T operator[](difference_type n) const;

    // Comparison operators
    template<typename Array_Ptr_T_, typename Value_T_>
    bool operator==(Iterator<Array_Ptr_T_, Value_T_> const& rhs) const;

    template<typename Array_Ptr_T_, typename Value_T_>
    bool operator!=(Iterator<Array_Ptr_T_, Value_T_> const& rhs) const;

    template<typename Array_Ptr_T_, typename Value_T_>
    bool operator<(Iterator<Array_Ptr_T_, Value_T_> const& rhs) const;

    template<typename Array_Ptr_T_, typename Value_T_>
    bool operator>(Iterator<Array_Ptr_T_, Value_T_> const& rhs) const;

    template<typename Array_Ptr_T_, typename Value_T_>
    bool operator<=(Iterator<Array_Ptr_T_, Value_T_> const& rhs) const;

    template<typename Array_Ptr_T_, typename Value_T_>
    bool operator>=(Iterator<Array_Ptr_T_, Value_T_> const& rhs) const;

    Array_Ptr_T array() const;
    detail::Length_T index() const;

  private:
    Array_Ptr_T array_;
    detail::Length_T index_;

    Object tmp_;
  };

  // Non-member operator+ for n + iterator (allows n + iterator syntax)
  template<typename Array_Ptr_T, typename Value_T>
  Array::Iterator<Array_Ptr_T, Value_T> operator+(
    detail::Length_T n,
    Array::Iterator<Array_Ptr_T, Value_T> const& it);
} // namespace Rice

#endif // Rice__Array__hpp_
