#include <utility>

namespace Rice
{
  namespace stl
  {
    template<typename T>
    class PairHelper
    {
      using First_T = typename T::first_type;
      using Second_T = typename T::second_type;
      // For pointer types, use the pointer directly; for non-pointer types, use a reference
      using First_Parameter_T = std::conditional_t<std::is_pointer_v<First_T>, std::remove_cv_t<First_T>, First_T&>;
      using Second_Parameter_T = std::conditional_t<std::is_pointer_v<Second_T>, std::remove_cv_t<Second_T>, Second_T&>;

    public:
      PairHelper(Data_Type<T> klass) : klass_(klass)
      {
        this->define_constructors();
        this->define_attributes();
        this->define_to_s();
      }

    private:
      void define_constructors()
      {
        if constexpr (std::is_default_constructible_v<T>)
        {
          klass_.define_constructor(Constructor<T>());
        }

        klass_.define_constructor(Constructor<T, First_Parameter_T, Second_Parameter_T>(), Arg("x").keepAlive(), Arg("y").keepAlive());

        if constexpr (std::is_copy_constructible_v<First_T> && std::is_copy_constructible_v<Second_T>)
        {
          klass_.define_constructor(Constructor<T, const T&>(), Arg("other"));
        }
      }

      void define_attributes()
      {
        // Access methods
        if constexpr (std::is_const_v<First_T> || detail::is_const_any_v<First_T>)
        {
          klass_.define_attr("first", &T::first, Rice::AttrAccess::Read, Return().keepAlive());
        }
        else
        {
          klass_.define_attr("first", &T::first, Rice::AttrAccess::ReadWrite, Arg("value").keepAlive(), Return().keepAlive());
        }

        if constexpr (std::is_const_v<Second_T> || detail::is_const_any_v<Second_T>)
        {
          klass_.define_attr("second", &T::second, Rice::AttrAccess::Read, Return().keepAlive());
        }
        else
        {
          klass_.define_attr("second", &T::second, Rice::AttrAccess::ReadWrite, Arg("value").keepAlive(), Return().keepAlive());
        }
      }

      void define_to_s()
      {
        if constexpr (detail::is_ostreamable_v<typename T::first_type> && detail::is_ostreamable_v<typename T::second_type>)
        {
          klass_.define_method("to_s", [](const T& pair)
            {
              std::stringstream stream;
              stream << "[" << pair.first << ", " << pair.second << "]";
              return stream.str();
            });
        }
        else
        {
          klass_.define_method("to_s", [](const T&)
          {
            return "[Not printable]";
          });
      }
      }

      private:
        Data_Type<T> klass_;
    };
  } // namespace

  template<typename T1, typename T2>
  Data_Type<std::pair<T1, T2>> define_pair(std::string klassName)
  {
    using Pair_T = std::pair<T1, T2>;
    using Data_Type_T = Data_Type<Pair_T>;

    if (klassName.empty())
    {
      detail::TypeDetail<Pair_T> typeDetail;
      klassName = typeDetail.rubyName();
    }

    Module rb_mStd = define_module("Std");
    if (Data_Type_T::check_defined(klassName, rb_mStd))
    {
      return Data_Type_T();
    }

    Identifier id(klassName);
    Data_Type_T result = define_class_under<detail::intrinsic_type<Pair_T>>(rb_mStd, id);
    stl::PairHelper helper(result);
    return result;
  }

  namespace detail
  {
    template<typename T1, typename T2>
    struct Type<std::pair<T1, T2>>
    {
      static bool verify()
      {
        detail::verifyType<T1>();
        detail::verifyType<T2>();

        if (!Data_Type<std::pair<T1, T2>>::is_defined())
        {
          define_pair<T1, T2>();
        }

        return true;
      }
    };
  }
}
