#ifndef Rice__detail__Wrapper__hpp_
#define Rice__detail__Wrapper__hpp_

namespace Rice
{
  class Director;
}

namespace Rice::detail
{
  // Stored in the data field of every rb_data_type_t that Rice creates so that Ruby objects that
  // wrap C++ objects can be told apart from other Ruby objects, such as a Thread. This is a fixed
  // value ("RICE"), and not an address, so that it is the same in every extension.
  inline void* const RICE_DATA_TYPE = reinterpret_cast<void*>(0x52494345);

  // The data type Rice creates for each C++ class. A base class is not always at the start of a derived class, so
  // it also stores how to convert a pointer to the C++ class to a pointer to its base class.
  struct WrapperType : public rb_data_type_t
  {
    void* (*toBase)(void*) = nullptr;
  };

  // Converts a pointer to an object of one type to a pointer to the same object as one of the types it inherits from
  void* toBaseType(void* address, const rb_data_type_t* type, const rb_data_type_t* baseType);

  class WrapperBase
  {
  public:
    static bool isConst(VALUE object);

  public:
    WrapperBase(rb_data_type_t* rb_data_type);
    virtual ~WrapperBase() = default;
    virtual void* get(rb_data_type_t* requestedType) = 0;

    // Is this a smart pointer that manages an object of the requested type?
    virtual bool isManaging(rb_data_type_t* requestedType);

    bool isConst();
    rb_data_type_t* rb_data_type() const;

    void ruby_mark();
    void addKeepAlive(VALUE value);
    const std::vector<VALUE>& getKeepAlive() const;
    void setKeepAlive(const std::vector<VALUE>& keepAlive);
    // Gives ownership of the C++ object to C++. Raises an exception if that would free it twice.
    virtual void release();

  protected:
    // Returns the address of the wrapped object as the requested type. If the object is a smart pointer then
    // the requested type can also be the type of the object it manages.
    template <typename T>
    void* getData(T* data, void* address, rb_data_type_t* requestedType);

    // The type of the object that a smart pointer manages, or null if T is not a smart pointer or the type is not bound
    template <typename T>
    static rb_data_type_t* managedType();

    template <typename T>
    static bool isManagedType(rb_data_type_t* requestedType);

    rb_data_type_t* rb_data_type_;
    bool isOwner_ = false;
    bool isReleased_ = false;
    bool isConst_ = false;

  private:
    // We use a vector for speed and memory locality versus a set which does
    // not scale well when getting to tens of thousands of objects (not expecting
    // that to happen...but just in case)
    std::vector<VALUE> keepAlive_;
  };

  template <typename T>
  class Wrapper : public WrapperBase
  {
  public:
    Wrapper(rb_data_type_t* rb_data_type, T& data);
    Wrapper(rb_data_type_t* rb_data_type, T&& data);
    ~Wrapper() = default;
    void* get(rb_data_type_t* requestedType) override;
    bool isManaging(rb_data_type_t* requestedType) override;
    void release() override;

  private:
    T data_;
  };

  template<typename T>
  class Wrapper<T&> : public WrapperBase
  {
  public:
    Wrapper(rb_data_type_t* rb_data_type, T& data, void* address);
    ~Wrapper();
    void* get(rb_data_type_t* requestedType) override;
    bool isManaging(rb_data_type_t* requestedType) override;

  private:
    T& data_;
    void* address_ = nullptr;
  };

  template <typename T>
  class Wrapper<T*> : public WrapperBase
  {
  public:
    Wrapper(rb_data_type_t* rb_data_type, T* data, void* address, bool isOwner);
    ~Wrapper();
    void* get(rb_data_type_t* requestedType) override;
    void release() override;
    bool isManaging(rb_data_type_t* requestedType) override;

  private:
    T* data_ = nullptr;

    // The address of the object that rb_data_type describes. It is different than data_ when data_ points
    // to a base class that is not at the start of the object.
    void* address_ = nullptr;
  };

  template <typename T>
  class Wrapper<T**> : public WrapperBase
  {
  public:
    // The address is not needed because a pointer to a pointer can't be converted to a base class
    Wrapper(rb_data_type_t* rb_data_type, T** data, void* address, bool isOwner);
    ~Wrapper();
    void* get(rb_data_type_t* requestedType) override;

  private:
    T** data_ = nullptr;
  };

  // ---- Helper Functions ---------
  template <typename T>
  Wrapper<T*>* wrapConstructed(VALUE value, rb_data_type_t* rb_data_type, T* data, VALUE source = Qnil);

  template <typename T>
  VALUE wrap(VALUE klass, rb_data_type_t* rb_data_type, T& data, bool isOwner);

  template <typename T>
  VALUE wrap(VALUE klass, rb_data_type_t* rb_data_type, T* data, bool isOwner);

  template <typename T>
  T* unwrap(VALUE value, rb_data_type_t* rb_data_type, bool takeOwnership);

  // Use for references and values, which unlike pointers must have an object
  template <typename T>
  T& unwrapReference(VALUE value, rb_data_type_t* rb_data_type, bool takeOwnership);

  template <typename Wrapper_T = WrapperBase>
  Wrapper_T* getWrapper(VALUE value, rb_data_type_t* rb_data_type);

  WrapperBase* getWrapper(VALUE value);

  bool isWrapped(VALUE value);

  // Does the Ruby object wrap a smart pointer that manages a T?
  template <typename T>
  bool isSmartPointerTo(VALUE value);
}
#endif // Rice__detail__Wrapper__hpp_
 
