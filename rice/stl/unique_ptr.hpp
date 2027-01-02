#ifndef Rice__stl__unique_ptr__hpp_
#define Rice__stl__unique_ptr__hpp_

namespace Rice
{
  template<typename T>
  Data_Type<std::unique_ptr<T>> define_unique_ptr(std::string klassName = "");
}

namespace Rice::detail
{
  template<typename T>
  constexpr bool is_smart_pointer_v<std::unique_ptr<T>> = true;
}

#include "unique_ptr.ipp"

#endif // Rice__stl__unique_ptr__hpp_