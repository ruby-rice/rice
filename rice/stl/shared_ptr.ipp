#include <memory>

namespace Rice
{
  template<typename T>
  Data_Type<std::shared_ptr<T>> define_shared_ptr(std::string klassName)
  {
    using SharedPtr_T = std::shared_ptr<T>;
    using Data_Type_T = Data_Type<SharedPtr_T>;

    if (klassName.empty())
    {
      detail::TypeDetail<SharedPtr_T> typeDetail;
      klassName = typeDetail.rubyName();
    }

    Module rb_mStd = define_module("Std");
    if (Data_Type_T::check_defined(klassName, rb_mStd))
    {
      return Data_Type_T();
    }

    Identifier id(klassName);
    Data_Type_T result = define_class_under<detail::intrinsic_type<SharedPtr_T>>(rb_mStd, id).
      define_method("get", &SharedPtr_T::get).
      define_method("swap", &SharedPtr_T::swap, Arg("r")).
      define_method("use_count", &SharedPtr_T::use_count).
      define_method("empty?", [](SharedPtr_T& self)->bool
      {
        return !self;
      });

    if constexpr (detail::is_complete_v<T> && !std::is_void_v<T>)
    {
      // is_abstract_v requires a complete type, so it must be nested inside the is_complete_v check
      if constexpr (!std::is_abstract_v<T>)
      {
        result.define_constructor(Constructor<SharedPtr_T, typename SharedPtr_T::element_type*>(), Arg("value").takeOwnership());
      }
    }

    // Forward methods to wrapped T
    if constexpr (detail::is_complete_v<T> && !std::is_void_v<T> && !std::is_fundamental_v<T>)
    {
      result.instance_eval(R"(
        define_method(:method_missing) do |method_name, *args, &block|
          self.get.send(method_name, *args, &block)
        end

        define_method(:respond_to_missing?) do |method_name, include_private = false|
          self.get.respond_to?(method_name, include_private)
        end
      )");
    }

    return result;
  }
}

// --------- Type ---------
namespace Rice::detail
{
  template<typename T>
  struct Type<std::shared_ptr<T>>
  {
    static bool verify()
    {
      bool result = true;
      if constexpr (std::is_fundamental_v<T>)
      {
        result = result && Type<Pointer<T>>::verify();
      }
      else
      {
        result = result && Type<T>::verify();
      }

      // We ALWAYS need to define the std::shared_ptr<T>, even if T is not bound, because it could be bound after this call
      define_shared_ptr<T>();

      return result;
    }
  };

#ifdef __GLIBCXX__
  // libstdc++ implementation detail: std::shared_ptr inherits from
  // std::__shared_ptr<T, _Lock_policy>. Methods like swap() expose this
  // internal type through their parameter signatures.
  template<typename T, __gnu_cxx::_Lock_policy Policy>
  struct Type<std::__shared_ptr<T, Policy>>
  {
    static bool verify()
    {
      return true;
    }
  };
#endif
}
