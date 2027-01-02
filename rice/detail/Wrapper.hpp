#ifndef Rice__detail__Wrapper__hpp_
#define Rice__detail__Wrapper__hpp_

namespace Rice::detail
{
  // Stored in the data field of every rb_data_type_t that Rice creates so that Ruby objects that
  // wrap C++ objects can be told apart from other Ruby objects, such as a Thread. This is a fixed
  // value ("RICE"), and not an address, so that it is the same in every extension.
  inline void* const RICE_DATA_TYPE = reinterpret_cast<void*>(0x52494345);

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
    // Returns data, or if it is a smart pointer the object it manages, depending on the requested type
    template <typename T>
    void* getData(T* data, rb_data_type_t* requestedType);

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
    Wrapper(rb_data_type_t* rb_data_type, T& data);
    ~Wrapper();
    void* get(rb_data_type_t* requestedType) override;
    bool isManaging(rb_data_type_t* requestedType) override;

  private:
    T& data_;
  };

  template <typename T>
  class Wrapper<T*> : public WrapperBase
  {
  public:
    Wrapper(rb_data_type_t* rb_data_type, T* data, bool isOwner);
    ~Wrapper();
    void* get(rb_data_type_t* requestedType) override;
    bool isManaging(rb_data_type_t* requestedType) override;

  private:
    T* data_ = nullptr;
  };

  template <typename T>
  class Wrapper<T**> : public WrapperBase
  {
  public:
    Wrapper(rb_data_type_t* rb_data_type, T** data, bool isOwner);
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
 
