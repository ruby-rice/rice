#include <memory>

namespace Rice::detail
{
  inline void* toBaseType(void* address, const rb_data_type_t* type, const rb_data_type_t* baseType)
  {
    while (type != baseType)
    {
      address = static_cast<const WrapperType*>(type)->toBase(address);
      type = type->parent;
    }
    return address;
  }

  inline bool WrapperBase::isConst(VALUE object)
  {
    WrapperBase* wrapper = getWrapper(object);
    return wrapper->isConst();
  }

  inline WrapperBase::WrapperBase(rb_data_type_t* rb_data_type) : rb_data_type_(rb_data_type)
  {
  }

  inline bool WrapperBase::isConst()
  {
    return this->isConst_;
  }

  inline rb_data_type_t* WrapperBase::rb_data_type() const
  {
    return this->rb_data_type_;
  }

  inline void WrapperBase::ruby_mark()
  {
    for (VALUE value : this->keepAlive_)
    {
      rb_gc_mark(value);
    }
  }

  inline void WrapperBase::addKeepAlive(VALUE value)
  {
    this->keepAlive_.push_back(value);
  }

  inline const std::vector<VALUE>& WrapperBase::getKeepAlive() const
  {
    return this->keepAlive_;
  }

  inline void WrapperBase::setKeepAlive(const std::vector<VALUE>& keepAlive)
  {
    this->keepAlive_ = keepAlive;
  }

  inline void WrapperBase::release()
  {
    if (this->isReleased_)
    {
      throw Exception(rb_eArgError, "ownership of this %s was already given to C++", this->rb_data_type_->wrap_struct_name);
    }

    this->isOwner_ = false;
    this->isReleased_ = true;
  }

  inline bool WrapperBase::isManaging(rb_data_type_t*)
  {
    return false;
  }

  template <typename T>
  inline rb_data_type_t* WrapperBase::managedType()
  {
    if constexpr (is_smart_pointer_v<std::remove_cv_t<T>>)
    {
      // Rice wraps pointers to fundamental types, such as int*, with the Pointer class
      using Element_T = intrinsic_type<typename T::element_type>;
      using Managed_T = std::conditional_t<std::is_fundamental_v<Element_T>, Pointer<Element_T>, Element_T>;
      return Data_Type<Managed_T>::is_bound() ? Data_Type<Managed_T>::ruby_data_type() : nullptr;
    }
    else
    {
      return nullptr;
    }
  }

  template <typename T>
  inline bool WrapperBase::isManagedType(rb_data_type_t* requestedType)
  {
    rb_data_type_t* type = managedType<T>();
    return type && rb_typeddata_inherited_p(type, requestedType);
  }

  template <typename T>
  inline void* WrapperBase::getData(T* data, void* address, rb_data_type_t* requestedType)
  {
    if (rb_typeddata_inherited_p(this->rb_data_type_, requestedType))
    {
      return toBaseType(address, this->rb_data_type_, requestedType);
    }

    if constexpr (is_smart_pointer_v<std::remove_cv_t<T>>)
    {
      if (isManagedType<T>(requestedType))
      {
        return toBaseType((void*)data->get(), managedType<T>(), requestedType);
      }
    }

    throw Exception(rb_eTypeError, "wrong argument type %s (expected %s)",
                    this->rb_data_type_->wrap_struct_name,
                    requestedType->wrap_struct_name);
  }

  // ----  Wrapper -----
  template <typename T>
  inline Wrapper<T>::Wrapper(rb_data_type_t* rb_data_type, T& data) : WrapperBase(rb_data_type), data_(data)
  {
    this->isConst_ = std::is_const_v<std::remove_reference_t<T>>;
  }

  template <typename T>
  inline Wrapper<T>::Wrapper(rb_data_type_t* rb_data_type, T&& data) : WrapperBase(rb_data_type), data_(std::move(data))
  {
  }

  template <typename T>
  inline void* Wrapper<T>::get(rb_data_type_t* requestedType)
  {
    return this->getData(&this->data_, (void*)&this->data_, requestedType);
  }

  template <typename T>
  inline bool Wrapper<T>::isManaging(rb_data_type_t* requestedType)
  {
    return this->template isManagedType<T>(requestedType);
  }

  template <typename T>
  inline void Wrapper<T>::release()
  {
    throw Exception(rb_eArgError, "cannot give ownership of this %s to C++ because it is stored inside the Ruby object",
                    this->rb_data_type_->wrap_struct_name);
  }

  // ----  Wrapper& -----
  template <typename T>
  inline Wrapper<T&>::Wrapper(rb_data_type_t* rb_data_type, T& data, void* address) :
    WrapperBase(rb_data_type), data_(data), address_(address)
  {
    this->isConst_ = std::is_const_v<std::remove_reference_t<T>>;
  }

  template <typename T>
  inline Wrapper<T&>::~Wrapper()
  {
    Registries::instance.instances.remove(this);
  }

  template <typename T>
  inline void* Wrapper<T&>::get(rb_data_type_t* requestedType)
  {
    return this->getData(&this->data_, this->address_, requestedType);
  }

  template <typename T>
  inline bool Wrapper<T&>::isManaging(rb_data_type_t* requestedType)
  {
    return this->template isManagedType<T>(requestedType);
  }

  // ----  Wrapper* -----
  template <typename T>
  inline Wrapper<T*>::Wrapper(rb_data_type_t* rb_data_type, T* data, void* address, bool isOwner) :
    WrapperBase(rb_data_type), data_(data), address_(address)
  {
    this->isOwner_ = isOwner;
    this->isConst_ = std::is_const_v<std::remove_pointer_t<T>>;
  }

  template <typename T>
  inline Wrapper<T*>::~Wrapper()
  {
    Registries::instance.instances.remove(this);

    if constexpr (is_complete_v<T>)
    {
      // is_polymorphic_v requires a complete type, so nest inside is_complete_v.
      // Deleting a polymorphic class through a non-virtual destructor is UB,
      // but it is safe if the destructor is virtual.
      if constexpr (std::is_destructible_v<T> && (!std::is_polymorphic_v<T> || std::has_virtual_destructor_v<T>))
      {
        if (this->isOwner_)
        {
          delete this->data_;
        }
      }
    }
  }

  template <typename T>
  inline void* Wrapper<T*>::get(rb_data_type_t* requestedType)
  {
    return this->getData(this->data_, this->address_, requestedType);
  }

  template <typename T>
  inline void Wrapper<T*>::release()
  {
    WrapperBase::release();

    if constexpr (is_complete_v<T>)
    {
      if constexpr (std::is_convertible_v<T*, Director*>)
      {
        this->data_->keepSelfAlive();
      }
    }
  }

  template <typename T>
  inline bool Wrapper<T*>::isManaging(rb_data_type_t* requestedType)
  {
    return this->template isManagedType<T>(requestedType);
  }

  // ----  Wrapper** -----
  template <typename T>
  inline Wrapper<T**>::Wrapper(rb_data_type_t* rb_data_type, T** data, void*, bool isOwner) :
    WrapperBase(rb_data_type), data_(data)
  {
    this->isOwner_ = isOwner;
    this->isConst_ = std::is_const_v<std::remove_pointer_t<std::remove_pointer_t<T>>>;
  }

  template <typename T>
  inline Wrapper<T**>::~Wrapper()
  {
    Registries::instance.instances.remove(this);

    if constexpr (is_complete_v<T>)
    {
      if constexpr (std::is_destructible_v<T>)
      {
        if (this->isOwner_)
        {
          delete this->data_;
        }
      }
    }
  }

  template <typename T>
  inline void* Wrapper<T**>::get(rb_data_type_t* requestedType)
  {
    if (rb_typeddata_inherited_p(this->rb_data_type_, requestedType))
    {
      return (void*)this->data_;
    }
    else
    {
      throw Exception(rb_eTypeError, "wrong argument type %s (expected %s)",
                      this->rb_data_type_->wrap_struct_name,
                      requestedType->wrap_struct_name);
    }
  }

  // ---- Helper Functions -------
  template <typename T>
  inline VALUE wrapLvalue(VALUE klass, rb_data_type_t* rb_data_type, T& data)
  {
    WrapperBase* wrapper = new Wrapper<T>(rb_data_type, data);
    return TypedData_Wrap_Struct(klass, rb_data_type, wrapper);
  }

  template <typename T>
  inline VALUE wrapRvalue(VALUE klass, rb_data_type_t* rb_data_type, T& data)
  {
    WrapperBase* wrapper = new Wrapper<T>(rb_data_type, std::move(data));
    return TypedData_Wrap_Struct(klass, rb_data_type, wrapper);
  }

  template <typename T>
  inline VALUE wrapReference(VALUE klass, rb_data_type_t* rb_data_type, T& data, bool isOwner)
  {
    void* address = Registries::instance.types.figureAddress(&data, rb_data_type);
    VALUE result = Registries::instance.instances.lookup(address, rb_data_type, isOwner);
    if (result == Qnil)
    {
      WrapperBase* wrapper = new Wrapper<T&>(rb_data_type, data, address);
      result = TypedData_Wrap_Struct(klass, rb_data_type, wrapper);
      Registries::instance.instances.add(address, rb_data_type, result, isOwner);
    }
    return result;
  }

  template <typename T>
  inline VALUE wrap(VALUE klass, rb_data_type_t* rb_data_type, T& data, bool isOwner)
  {
    // Incomplete types can't be copied/moved, just wrap as reference
    if constexpr (!is_complete_v<T>)
    {
      return wrapReference(klass, rb_data_type, data, isOwner);
    }
    // If Ruby is not the owner then wrap the reference
    else if (!isOwner)
    {
      return wrapReference(klass, rb_data_type, data, isOwner);
    }
    // std::is_copy_constructible_v<std::vector<std::unique_ptr<T>>>> returns true. Sigh.
    else if constexpr (detail::is_std_vector_v<T>)
    {
      if constexpr (std::is_copy_constructible_v<typename T::value_type>)
      {
        return wrapLvalue(klass, rb_data_type, data);
      }
      else
      {
        return wrapRvalue(klass, rb_data_type, data);
      }
    }

    // Ruby is the owner so copy data
    else if constexpr (std::is_copy_constructible_v<T>)
    {
      return wrapLvalue(klass, rb_data_type, data);
    }

    // Ruby is the owner so move data
    else if constexpr (std::is_move_constructible_v<T>)
    {
      return wrapRvalue(klass, rb_data_type, data);
    }

    else
    {
      detail::TypeDetail<T> typeDetail;
      std::string message = "Rice was directed to take ownership of a C++ object but it does not have an accessible copy or move constructor. Type: " +
        typeDetail.name();
      throw std::runtime_error(message);
    }
  };

  template <typename T>
  inline VALUE wrap(VALUE klass, rb_data_type_t* rb_data_type, T* data, bool isOwner)
  {
    void* address = Registries::instance.types.figureAddress(data, rb_data_type);
    VALUE result = Registries::instance.instances.lookup(address, rb_data_type, isOwner);

    if (result != Qnil)
      return result;

    WrapperBase* wrapper = new Wrapper<T*>(rb_data_type, data, address, isOwner);
    result = TypedData_Wrap_Struct(klass, rb_data_type, wrapper);

    Registries::instance.instances.add(address, rb_data_type, result, isOwner);
    return result;
  };

  template <typename T>
  inline T* unwrap(VALUE value, rb_data_type_t* rb_data_type, bool takeOwnership)
  {
    if (!isWrapped(value))
    {
      std::string message = "The Ruby object does not wrap a C++ object. It is actually a " +
        std::string(detail::protect(rb_obj_classname, value)) + ".";
      throw std::runtime_error(message);
    }

    WrapperBase* wrapper = static_cast<WrapperBase*>(RTYPEDDATA_DATA(value));

    if (wrapper == nullptr)
    {
      std::string message = "Wrapped C++ object is nil. Did you override " +
                            std::string(detail::protect(rb_obj_classname, value)) +
                            "#initialize and forget to call super?";

      throw std::runtime_error(message);
    }

    T* result = static_cast<T*>(wrapper->get(rb_data_type));

    if (takeOwnership)
    {
      wrapper->release();
      Registries::instance.instances.removeOwned(wrapper);
    }

    return result;
  }

  template <typename T>
  inline T& unwrapReference(VALUE value, rb_data_type_t* rb_data_type, bool takeOwnership)
  {
    T* data = unwrap<T>(value, rb_data_type, takeOwnership);

    // A smart pointer may not have an object
    if (!data)
    {
      throw Exception(rb_eArgError, "%s is empty, so there is no C++ object to pass",
                      detail::protect(rb_obj_classname, value));
    }

    return *data;
  }
    
  template <typename Wrapper_T>
  inline Wrapper_T* getWrapper(VALUE value, rb_data_type_t* rb_data_type)
  {
    WrapperBase* wrapper = nullptr;
    TypedData_Get_Struct(value, WrapperBase, rb_data_type, wrapper);
    return dynamic_cast<Wrapper_T*>(wrapper);
  }

  inline WrapperBase* getWrapper(VALUE value)
  {
    // Turn off spurious warning on g++ 12
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Warray-bounds"
#endif

    if (rb_type(value) != RUBY_T_DATA || !RTYPEDDATA_P(value))
    {
      throw Exception(rb_eTypeError, "wrong argument type %s (expected %s)",
                      detail::protect(rb_obj_classname, value),
                      "wrapped C++ object");
    }

    return static_cast<WrapperBase*>(RTYPEDDATA_DATA(value));
    
    #if defined(__GNUC__) || defined(__clang__)
    #pragma GCC diagnostic pop
    #endif
  }

  // Does the Ruby object wrap a C++ object?
  inline bool isWrapped(VALUE value)
  {
    return rb_type(value) == RUBY_T_DATA && RTYPEDDATA_P(value) && RTYPEDDATA_TYPE(value)->data == RICE_DATA_TYPE;
  }

  template <typename T>
  inline bool isSmartPointerTo(VALUE value)
  {
    if (!Data_Type<T>::is_bound() || !isWrapped(value))
    {
      return false;
    }

    // There is no wrapper if initialize did not run
    WrapperBase* wrapper = getWrapper(value);
    return wrapper && wrapper->isManaging(Data_Type<T>::ruby_data_type());
  }

  template <typename T>
  inline Wrapper<T*>* wrapConstructed(VALUE value, rb_data_type_t* rb_data_type, T* data, VALUE source)
  {
    using Wrapper_T = Wrapper<T*>;

    // The type of the Ruby object is not always rb_data_type. If T is a Director then it is the type T inherits from.
    WrapperBase* existing = getWrapper(value);
    if (existing)
    {
      Registries::instance.instances.remove(existing);
      delete existing;
    }

    Wrapper_T* wrapper = new Wrapper_T(rb_data_type, data, (void*)data, true);
    RTYPEDDATA_DATA(value) = wrapper;

    Registries::instance.instances.add(data, rb_data_type, value, true);

    // Copy keepAlive references from the source object (used by initialize_copy
    // so that cloned containers directly protect the same Ruby objects)
    if (source != Qnil)
    {
      WrapperBase* sourceWrapper = getWrapper(source);
      wrapper->setKeepAlive(sourceWrapper->getKeepAlive());
    }

    return wrapper;
  }
}
