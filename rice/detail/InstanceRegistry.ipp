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
        return it->second;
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

    this->objectMap_[Key_T((void*)cppInstance, rb_data_type)] = rubyInstance;
  }

  inline void InstanceRegistry::remove(void* cppInstance, rb_data_type_t* rb_data_type)
  {
    this->objectMap_.erase(Key_T(cppInstance, rb_data_type));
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
