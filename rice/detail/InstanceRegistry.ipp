#include <memory>

namespace Rice::detail
{
  template <typename T>
  inline VALUE InstanceRegistry::lookup(T* cppInstance, rb_data_type_t* rb_data_type, bool isOwner)
  {
    if (!this->shouldTrack(isOwner))
    {
      return Qnil;
    }

    // Look through the objects at this address for one that is the requested type or inherits from it
    void* address = (void*)cppInstance;
    auto it = this->objectMap_.lower_bound(Key_T(address, nullptr));
    for (; it != this->objectMap_.end() && it->first.first == address; ++it)
    {
      if (rb_typeddata_inherited_p(it->first.second, rb_data_type))
      {
        return it->second.value;
      }
    }

    return Qnil;
  }

  template <typename T>
  inline void InstanceRegistry::add(T* cppInstance, rb_data_type_t* rb_data_type, VALUE rubyInstance, bool isOwner)
  {
    if (!this->shouldTrack(isOwner))
    {
      return;
    }

    this->objectMap_[Key_T((void*)cppInstance, rb_data_type)] = Instance{ rubyInstance, getWrapper(rubyInstance) };
  }

  // With Mode::Owned, Ruby objects that do not own their C++ object are not registered. When one of
  // them is destroyed, do not remove the entry of the Ruby object that is the owner.
  inline void InstanceRegistry::remove(WrapperBase* wrapper)
  {
    rb_data_type_t* rb_data_type = wrapper->rb_data_type();
    auto it = this->objectMap_.find(Key_T(wrapper->get(rb_data_type), rb_data_type));
    if (it != this->objectMap_.end() && it->second.wrapper == wrapper)
    {
      this->objectMap_.erase(it);
    }
  }

  // C++ can free the object at any time, and create a new one at the same address, without Ruby knowing.
  // With Mode::All it stays registered because that mode also tracks objects that C++ owns.
  inline void InstanceRegistry::removeOwned(WrapperBase* wrapper)
  {
    if (!this->shouldTrack(false))
    {
      this->remove(wrapper);
    }
  }

  inline void InstanceRegistry::clear()
  {
    this->objectMap_.clear();
  }

  inline bool InstanceRegistry::shouldTrack(bool isOwner) const
  {
    switch (this->mode)
    {
      case Mode::Off:
        return false;
      case Mode::Owned:
        return isOwner;
      case Mode::All:
        return true;
      default:
        return false;
    }
  }
}
