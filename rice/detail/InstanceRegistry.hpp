#ifndef Rice__detail__InstanceRegistry__hpp_
#define Rice__detail__InstanceRegistry__hpp_

#include <type_traits>

namespace Rice::detail
{
  class InstanceRegistry
  {
  public:
    enum class Mode
    {
      Off,
      Owned,
      All
    };

    template <typename T>
    VALUE lookup(T* cppInstance, rb_data_type_t* rb_data_type, bool isOwner);

    template <typename T>
    void add(T* cppInstance, rb_data_type_t* rb_data_type, VALUE rubyInstance, bool isOwner);

    void remove(WrapperBase* wrapper);

    // Call this when Ruby gives ownership of an object to C++
    void removeOwned(WrapperBase* wrapper);
    void clear();

  public:
    Mode mode = Mode::Owned;

  private:
    bool shouldTrack(bool isOwner) const;

    // The key includes the type because different objects can have the same address. For example,
    // an object and its first member.
    using Key_T = std::pair<void*, rb_data_type_t*>;

    struct Instance
    {
      VALUE value;
      WrapperBase* wrapper;
    };

    std::map<Key_T, Instance> objectMap_;
  };
} // namespace Rice::detail

#endif // Rice__detail__InstanceRegistry__hpp_
