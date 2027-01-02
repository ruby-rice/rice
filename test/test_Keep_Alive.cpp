#include "unittest.hpp"
#include "embed_ruby.hpp"
#include <rice/rice.hpp>

using namespace Rice;

TESTSUITE(Keep_Alive);

namespace
{
  class Listener {
    public:
      virtual ~Listener() = default;
      virtual int getValue() { return 4; }
  };

  /**
   * This class will receive a new Listener instance
   * from Ruby
   */
  class ListenerContainer
  {
    public:
      void addListener(Listener* listener) 
      {
        mListeners.push_back(listener);
      }

      void removeListener(Listener* listener)
      {
        auto iter = std::find(mListeners.begin(), mListeners.end(), listener);
        mListeners.erase(iter);
      }

      int process()
      {
        std::vector<Listener*>::iterator i = mListeners.begin();
        int accum = 0;
        for(; i != mListeners.end(); i++)
        {
          accum += (*i)->getValue();
        }

        return accum;
      }

      size_t listenerCount()
      { 
        return mListeners.size();
      }

    private:
      std::vector<Listener*> mListeners;
  };
}

SETUP(Keep_Alive)
{
  embed_ruby();
}

TEARDOWN(Keep_Alive)
{
  rb_gc_start();
}

TESTCASE(test_arg)
{
  define_class<Listener>("Listener")
    .define_constructor(Constructor<Listener>())
    .define_method("get_value", &Listener::getValue);

  define_class<ListenerContainer>("ListenerContainer")
    .define_constructor(Constructor<ListenerContainer>())
    .define_method("add_listener", &ListenerContainer::addListener, Arg("listener").keepAlive())
    .define_method("process", &ListenerContainer::process)
    .define_method("listener_count", &ListenerContainer::listenerCount);

  Module m = define_module("TestingModule");
  Object handler = m.module_eval("@handler = ListenerContainer.new");

  ASSERT_EQUAL(INT2NUM(0), handler.call("listener_count").value());

  m.module_eval(R"EOS(class MyListener < Listener
                        end)EOS");

  m.module_eval("@handler.add_listener(MyListener.new)");

  // Without keep alive, this GC will crash the program because MyListener is no longer in scope
  rb_gc_start();

  ASSERT_EQUAL(INT2NUM(1), handler.call("listener_count").value());
  ASSERT_EQUAL(INT2NUM(4), handler.call("process").value());

  // Without keep alive, this GC will crash the program because MyListener is no longer in scope
  rb_gc_start();
  m.module_eval("@handler.add_listener(Listener.new)");

  ASSERT_EQUAL(INT2NUM(2), handler.call("listener_count").value());
  ASSERT_EQUAL(INT2NUM(8), handler.call("process").value());
}

namespace
{
  class Connection; 

  class Column
  {
  public:
    Column(Connection& connection, uint32_t index) : connection_(connection), index_(index)
    {
    }

    uint32_t index()
    {
      return this->index_;
    }

  private:
    Connection& connection_;
    uint32_t index_;
  };

  class Connection
  {
  public:
    Column getColumn(uint32_t index)
    {
      return Column(*this, index);
    }
  };
}

Object getColumn(Module& m, uint32_t)
{
  Object connection = m.module_eval("Connection.new");
  return connection.call("getColumn", 3);
}

TESTCASE(test_return)
{
  define_class<Column>("Column")
    .define_method("index", &Column::index);

  define_class<Connection>("Connection")
    .define_constructor(Constructor<Connection>())
    .define_method("getColumn", &Connection::getColumn, Return().keepAlive());

  Module m = define_module("TestingModule");

  Object column = getColumn(m, 3);
  rb_gc_start();
  Object index = column.call("index");
  ASSERT_EQUAL(3, detail::From_Ruby<int>().convert(index));
}

namespace
{
  class Nest
  {
  public:
    Listener* missing()
    {
      return nullptr;
    }
  };
}

TESTCASE(test_return_nil)
{
  define_class<Listener>("Listener");

  define_class<Nest>("Nest")
    .define_constructor(Constructor<Nest>())
    .define_method("missing", &Nest::missing, Return().keepAlive());

  Module m = define_module("TestingModule");
  Object result = m.module_eval("Nest.new.missing");
  ASSERT(result.is_nil());
}

namespace
{
  // Counts how many instances have not been freed
  class Plugin
  {
  public:
    static inline int count = 0;

    Plugin() { count++; }
    Plugin(const Plugin&) = delete;
    ~Plugin() { count--; }
  };

  class PluginHost
  {
  public:
    PluginHost() = default;

    PluginHost(Plugin*)
    {
      throw std::runtime_error("invalid plugin");
    }

    // Stores the plugin and then throws an exception
    void add(Plugin* plugin)
    {
      this->plugins_.push_back(plugin);
      throw std::runtime_error("too many plugins");
    }

  private:
    std::vector<Plugin*> plugins_;
  };
}

TESTCASE(test_arg_exception)
{
  define_class<Plugin>("Plugin")
    .define_constructor(Constructor<Plugin>());

  define_class<PluginHost>("PluginHost")
    .define_constructor(Constructor<PluginHost>())
    .define_method("add", &PluginHost::add, Arg("plugin").keepAlive())
    .define_method("add_without_gvl", &PluginHost::add, Arg("plugin").keepAlive(), NoGVL())
    .define_function("add_function", [](Plugin*)
    {
      throw std::runtime_error("too many plugins");
    }, Arg("plugin").keepAlive());

  Module m = define_module("TestingModule");
  for (std::string method : { "add", "add_without_gvl", "add_function" })
  {
    std::string code = R"(
      host = PluginHost.new
      100.times do
        host.)" + method + R"((Plugin.new)
      rescue => error
        raise unless error.message == "too many plugins"
      end
      3.times { GC.start }
      host
    )";
    Object host = m.module_eval(code);

    // The host can still use the plugins
    ASSERT((Plugin::count >= 100));
    ASSERT_EQUAL("PluginHost", host.class_name().str());
  }
}

TESTCASE(test_arg_exception_without_self)
{
  define_class<Plugin>("Plugin")
    .define_constructor(Constructor<Plugin>());

  define_class<PluginHost>("PluginHost")
    .define_constructor(Constructor<PluginHost, Plugin*>(), Arg("plugin").keepAlive());

  Module m = define_module("TestingModule");
  m.define_module_function("check_plugin", [](Plugin*)
  {
    throw std::runtime_error("invalid plugin");
  }, Arg("plugin").keepAlive());

  // There is no C++ object that can keep the plugin alive, so the original exception must be raised
  for (std::string expression : { "PluginHost.new(Plugin.new)", "TestingModule.check_plugin(Plugin.new)" })
  {
    ASSERT_EXCEPTION_CHECK(
      Exception,
      m.module_eval(expression),
      ASSERT_EQUAL("invalid plugin", ex.what()));
  }
}
