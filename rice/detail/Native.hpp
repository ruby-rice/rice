#ifndef Rice__detail__Native__hpp_
#define Rice__detail__Native__hpp_

namespace Rice::detail
{
  // A std::optional cannot hold a reference, so an optional Object& is returned as a std::reference_wrapper
  template<typename T>
  constexpr bool is_ruby_object_reference_v<std::optional<std::reference_wrapper<T>>> = is_ruby_object_v<T>;

  template<typename T>
  constexpr bool is_ruby_object_reference_v<std::optional<T*>> = is_ruby_object_v<T>;

  // Use when a method returns an element of a container by value. The element keeps the container alive
  // unless it is a Ruby object. See Native::checkKeepAlive.
  template<typename Element_T>
  Return keepAliveElement()
  {
    Return result;
    if constexpr (!is_ruby_object_v<Element_T>)
    {
      result.keepAlive();
    }
    return result;
  }

  class Native;

  class Resolved
  {
  public:
    inline bool operator<(Resolved other);
    inline bool operator>(Resolved other);

    double score;  // Combined score: minParameterScore * parameterMatch
    Native* native;
  };

  enum class NativeKind
  {
    Function,
    Method,
    Iterator,
    AttributeReader,
    AttributeWriter,
    Proc,
    Callback
  };

  class Native
  {
  public:
    static VALUE resolve(int argc, VALUE* argv, VALUE self);
  public:
    Native(std::string name);
    Native(std::string name, std::unique_ptr<Return>&& returnInfo);
    Native(std::string name, std::unique_ptr<Return>&& returnInfo, std::vector<std::unique_ptr<ParameterAbstract>>&& parameters);
    virtual ~Native() = default;

    Native(const Native&) = delete;
    Native(Native&&) = delete;
    void operator=(const Native&) = delete;
    void operator=(Native&&) = delete;

    virtual Resolved matches(std::map<std::string, VALUE>& values);
    virtual VALUE operator()(std::map<std::string, VALUE>& values, VALUE self) = 0;
    virtual std::string toString() = 0;

    // Ruby API access
    std::string name();
    std::vector<const ParameterAbstract*> parameters();
    virtual NativeKind kind() = 0;
    virtual VALUE returnKlass() = 0;

  protected:
    template<typename T, bool isBuffer>
    static void verify_type();

    static Exception createArgumentError(const std::string& message);
    static std::map<std::string, VALUE> readRubyArgs(size_t argc, const VALUE* argv);
    std::vector<std::optional<VALUE>> getRubyValues(std::map<std::string, VALUE> values, bool validate);
    ParameterAbstract* getParameterByName(std::string name);
    double matchParameters(std::vector<std::optional<VALUE>>& values, size_t argc);

    template<typename Parameter_Tuple, typename... Arg_Ts>
    static std::vector<std::unique_ptr<ParameterAbstract>> create_parameters(Arg_Ts&& ...args);

    template<typename... Arg_Ts>
    static std::unique_ptr<Return> create_return(Arg_Ts& ...args);

    // Do we need to keep alive any arguments?
    template<typename Return_T>
    void checkKeepAlive(VALUE self, VALUE returnValue, std::vector<std::optional<VALUE>>& rubyValues);
    void keepAliveArguments(VALUE self, std::vector<std::optional<VALUE>>& rubyValues);
    void keepAliveArgumentsOnException(VALUE self, std::vector<std::optional<VALUE>>& rubyValues);
    static void keepAliveReturn(VALUE returnValue, VALUE self);

  private:
    template<typename Parameter_Tuple, typename Arg_Tuple, std::size_t ...Indices>
    static inline void create_parameters_impl(std::vector<std::unique_ptr<ParameterAbstract>>& parameters, std::index_sequence<Indices...> indices, std::vector<std::unique_ptr<Arg>>&& args);

    template<typename Parameter_Tuple, typename Arg_Tuple, size_t I>
    static void verify_parameter();

  protected:
    std::string name_;
    std::unique_ptr<Return> returnInfo_;
    std::vector<std::unique_ptr<ParameterAbstract>> parameters_;
  };
}

#endif // Rice__detail__Native__hpp_
