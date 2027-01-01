#ifndef Rice__Buffer__hpp_
#define Rice__Buffer__hpp_

namespace Rice
{
  template<typename T, typename = void>
  class Buffer;
    
  template<typename T>
  class Buffer<T, std::enable_if_t<!std::is_pointer_v<T> && !std::is_void_v<T>>>
  {
  public:
    Buffer(T* pointer);
    Buffer(T* pointer, size_t size);
    Buffer(VALUE value);
    Buffer(VALUE value, size_t size);

    ~Buffer();

    Buffer(const Buffer& other) = delete;
    Buffer(Buffer&& other);

    Buffer& operator=(const Buffer& other) = delete;
    Buffer& operator=(Buffer&& other);
    T& operator[](size_t index);

    T* ptr();
    T& reference();
    T* release();

    size_t size() const;

    // Ruby API
    VALUE toString() const;

    VALUE bytes() const;
    VALUE bytes(size_t count) const;

    Array toArray() const;
    Array toArray(size_t count) const;

    bool isOwner() const;
    void setOwner(bool value);

  private:
    void fromBuiltinType(VALUE value, size_t size);
    void fromWrappedType(VALUE value, size_t size);

    bool m_owner = false;
    // Were the objects constructed one by one in memory allocated by operator new[]?
    bool m_placed = false;
    size_t m_size = 0;
    // std::unique_ptr would be great but std::unique_ptr<void> isn't allowed. Mutable is needed to
    // support const T* buffers
    mutable T* m_buffer = nullptr;
  };

  template<typename T>
  class Buffer<T*, std::enable_if_t<!detail::is_wrapped_v<T> && !std::is_void_v<T>>>
  {
  public:
    Buffer(T** pointer);
    Buffer(T** pointer, size_t size);
    Buffer(VALUE value);
    Buffer(VALUE value, size_t size);

    ~Buffer();

    Buffer(const Buffer& other) = delete;
    Buffer(Buffer&& other);

    Buffer& operator=(const Buffer& other) = delete;
    Buffer& operator=(Buffer&& other);

    T* operator[](size_t index);

    T** ptr();
    T** release();

    size_t size() const;

    // Ruby API
    VALUE toString() const;

    VALUE bytes() const;
    VALUE bytes(size_t count) const;

    Array toArray() const;
    Array toArray(size_t count) const;

    void setOwner(bool value);
    bool isOwner() const;

  private:
    bool m_owner = false;
    size_t m_size = 0;
    T** m_buffer = nullptr;
  };

  template<typename T>
  class Buffer<T*, std::enable_if_t<detail::is_wrapped_v<T>>>
  {
  public:
    Buffer(T** pointer);
    Buffer(T** pointer, size_t size);
    Buffer(VALUE value);
    Buffer(VALUE value, size_t size);

    ~Buffer();

    Buffer(const Buffer& other) = delete;
    Buffer(Buffer&& other);

    Buffer& operator=(const Buffer& other) = delete;
    Buffer& operator=(Buffer&& other);

    T* operator[](size_t index);

    T** ptr();
    T** release();

    size_t size() const;

    // Ruby API
    VALUE toString() const;

    VALUE bytes() const;
    VALUE bytes(size_t count) const;

    Array toArray() const;
    Array toArray(size_t count) const;

    void setOwner(bool value);
    bool isOwner() const;

  private:
    bool m_owner = false;
    size_t m_size = 0;
    T** m_buffer = nullptr;
  };

  template<typename T>
  class Buffer<T, std::enable_if_t<std::is_void_v<T>>>
  {
  public:
    Buffer(T* pointer);
    Buffer(VALUE value);
    Buffer(VALUE value, size_t size);

    ~Buffer();

    Buffer(const Buffer& other) = delete;
    Buffer(Buffer&& other);

    Buffer& operator=(const Buffer& other) = delete;
    Buffer& operator=(Buffer&& other);

    size_t size() const;

    VALUE bytes(size_t count) const;
    VALUE bytes() const;

    T* ptr();
    T* release();

  private:
    bool m_owner = false;
    size_t m_size = 0;
    T* m_buffer = nullptr;
  };

  // Specialization for void* - can't create arrays of void, so this is a minimal wrapper
  template<typename T>
  class Buffer<T*, std::enable_if_t<std::is_void_v<T>>>
  {
  public:
    Buffer(T** pointer);
    Buffer(T** pointer, size_t size);

    Buffer(const Buffer& other) = delete;
    Buffer(Buffer&& other);

    Buffer& operator=(const Buffer& other) = delete;
    Buffer& operator=(Buffer&& other);

    size_t size() const;

    T** ptr();
    T** release();

  private:
    bool m_owner = false;
    size_t m_size = 0;
    T** m_buffer = nullptr;
  };

  template<typename T>
  Data_Type<Buffer<T>> define_buffer(std::string klassName = "");
}

#endif // Rice__Buffer__hpp_