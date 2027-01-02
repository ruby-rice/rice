#include "unittest.hpp"
#include "embed_ruby.hpp"
#include <rice/rice.hpp>

#include <vector>

using namespace Rice;

TESTSUITE(Director);

SETUP(Director)
{
  embed_ruby();
}

TEARDOWN(Director)
{
  rb_gc_start();
}

namespace {
  /**
   * Abstract base class
   */
  class Worker
  {
    public:
      virtual ~Worker() = default;

      int getNumber() { return 12; }

      virtual int doSomething(int num) { return num * 4; }

      virtual int process(int num) = 0;
  };

  /**
   * Subclass that implements pure virtual
   */
  class MultiplyWorker : public Worker {
    public:
      virtual ~MultiplyWorker() { }

      virtual int process(int num) { return num * 2; }
  };

  /**
   * Class to handle workers
   */
  class Handler
  {
    std::vector<Worker*> mWorkers;

    public:

      void addWorker(Worker* worker)
      {
        mWorkers.push_back(worker);
      }

      int processWorkers(int start)
      {
        std::vector<Worker*>::iterator i = mWorkers.begin();
        int results = start;

        for(; i != mWorkers.end(); i++)
        {
          results = (*i)->process(results);
        }

        return results;
      }
  };

  /**
   * Our Director wrapper of Worker
   */
  class WorkerDirector : public Worker, public Rice::Director
  {
    public:
      WorkerDirector(Object self) : Director(self) { }

      virtual int process(int num)
      {
        return detail::From_Ruby<int>().convert( getSelf().call("process", num) );
      }

      int default_process(int)
      {
        raisePureVirtual();
      }

      virtual int doSomething(int num)
      {
        return detail::From_Ruby<int>().convert( getSelf().call("do_something", num) );
      }

      int default_doSomething(int num)
      {
        return Worker::doSomething(num);
      }
  };
};

TESTCASE(exposes_worker_as_instantiatable_class)
{
  define_class<Worker>("Worker")
    .define_director<WorkerDirector>()
    .define_constructor(Constructor<WorkerDirector, Object>())
    .define_method("get_number", &Worker::getNumber);

  Module m = define_module("Testing");

  std::string code = R"(worker = Worker.new
                        worker.get_number)";

  Object result = m.module_eval(code);

  ASSERT_EQUAL(12, detail::From_Ruby<int>().convert(result.value()));
}

TESTCASE(can_call_virtual_methods_on_base_class)
{
  define_class<Worker>("Worker")
    .define_director<WorkerDirector>()
    .define_constructor(Constructor<WorkerDirector, Object>())
    .define_method("get_number", &Worker::getNumber)
    .define_method("do_something", &WorkerDirector::default_doSomething);

  Module m = define_module("Testing");

  std::string code = R"(worker = Worker.new
                        worker.do_something(4))";

  Object result = m.module_eval(code);

  ASSERT_EQUAL(16, detail::From_Ruby<int>().convert(result.value()));
}

TESTCASE(super_calls_pass_execution_up_the_inheritance_chain)
{
  define_class<Worker>("Worker")
    .define_director<WorkerDirector>()
    .define_constructor(Constructor<WorkerDirector, Object>())
    .define_method("do_something", &WorkerDirector::default_doSomething);

  Module m = define_module("Testing");

  std::string code = R"(class RubyWorker < Worker
                          def do_something(num)
                            super * num
                          end
                        end)";

  m.module_eval(code);

  code = R"(worker = RubyWorker.new
            worker.do_something(10))";

  Object result = m.module_eval(code);

  ASSERT_EQUAL(400, detail::From_Ruby<int>().convert(result.value()));
}

TESTCASE(super_calls_on_pure_virtual_raise_error)
{
  define_class<Worker>("Worker")
    .define_director<WorkerDirector>()
    .define_constructor(Constructor<WorkerDirector, Object>())
    .define_method("process", &WorkerDirector::default_process);

  Module m = define_module("Testing");

  std::string code = R"(class RubyWorker < Worker
                          def process(num)
                            super
                          end
                        end)";

  m.module_eval(code);

  code = R"(worker = RubyWorker.new
            worker.process(10))";

  ASSERT_EXCEPTION_CHECK(
      Exception,
      m.module_eval(code),
      ASSERT_EQUAL(rb_eNotImpError, rb_class_of(ex.value()))
  );
}

TESTCASE(polymorphic_calls_head_down_the_call_chain)
{
  define_class<Handler>("Handler")
    .define_constructor(Constructor<Handler>())
    .define_method("add_worker", &Handler::addWorker, Arg("worker").keepAlive())
    .define_method("process_workers", &Handler::processWorkers);

  define_class<Worker>("Worker")
    .define_director<WorkerDirector>()
    .define_constructor(Constructor<WorkerDirector, Object>())
    .define_method("process", &WorkerDirector::default_process);

  Module m = define_module("Testing");

  std::string code = R"(class EchoWorker < Worker
                          def process(num)
                            num + 2
                          end
                        end

                        class DoubleWorker < Worker
                          def process(num)
                            num * 2
                          end
                        end

                        $handler = Handler.new
                        $handler.add_worker(EchoWorker.new)
                        $handler.add_worker(DoubleWorker.new))";

  m.module_eval(code);

  Object result = m.module_eval("$handler.process_workers(5)");

  // Hit's EchoWorker, so 5 + 2, then passes that to DoubleWorker, so 7 * 2 = 14
  ASSERT_EQUAL(14, detail::From_Ruby<int>().convert(result.value()));
}

namespace {

  class CallsSelf
  {
    public:
      virtual ~CallsSelf()
      {
      }

      int doIt(int in)
      {
        return doItImpl(in); 
      }

      virtual int doItImpl(int in) = 0;
  };

  class CallsSelfDirector : public CallsSelf, public Director
  {
    public:
      CallsSelfDirector(Object self) : Director(self) { }
      virtual ~CallsSelfDirector() { }

      virtual int doItImpl(int in)
      {
        return detail::From_Ruby<int>().convert( getSelf().call("do_it_impl", in) );
      }

      int default_doItImpl(int)
      {
        raisePureVirtual();
      }
  };

  struct MyCallsSelf : CallsSelf
  {
    MyCallsSelf() { }
    virtual ~MyCallsSelf() { }

    int doItImpl(int in) { return in * 12; }
  };

  // Abstract type return types handled properly
  CallsSelf* getCallsSelf()
  {
    return new MyCallsSelf();
  }

  // Abstract type Argument types handled properly
  int doItOnPointer(CallsSelf* obj, int in)
  {
    return obj->doIt(in);
  }

  int doItOnReference(CallsSelf& obj, int in)
  {
    return obj.doIt(in);
  }
}

TESTCASE(mix_of_polymorphic_calls_and_inheritance_dont_cause_infinite_loops)
{
  define_class<CallsSelf>("CallsSelf")
    .define_director<CallsSelfDirector>()
    .define_constructor(Constructor<CallsSelfDirector, Rice::Object>())
    .define_method("do_it_impl", &CallsSelfDirector::default_doItImpl)
    .define_method("do_it", &CallsSelf::doIt);

  Module m = define_module("Testing");

  std::string code = R"(class MySelf < CallsSelf
                          def do_it_impl(num)
                            num * 10
                          end
                        end

                        c = MySelf.new
                        c.do_it(10))";

  Object result = m.module_eval(code);

  ASSERT_EQUAL(100, detail::From_Ruby<int>().convert(result.value()));
}

TESTCASE(director_class_super_classes_get_type_bound)
{
  Module m = define_module("Testing");
  m.define_module_function("get_calls_self", &getCallsSelf);

  define_class<CallsSelf>("CallsSelf")
    .define_director<CallsSelfDirector>()
    .define_constructor(Constructor<CallsSelfDirector, Rice::Object>())
    .define_method("do_it_impl", &CallsSelfDirector::default_doItImpl)
    .define_method("do_it", &CallsSelf::doIt);

  Object result = m.module_eval(R"(cs = Testing::get_calls_self
                                     cs.do_it(3))");
  ASSERT_EQUAL(36, detail::From_Ruby<int>().convert(result.value()));
}

TESTCASE(director_allows_abstract_types_used_as_parameters_pointers)
{
  Module m = define_module("Testing");
  m.define_module_function("do_it_on_pointer", &doItOnPointer);

  define_class<CallsSelf>("CallsSelf")
    .define_director<CallsSelfDirector>()
    .define_constructor(Constructor<CallsSelfDirector, Rice::Object>())
    .define_method("do_it_impl", &CallsSelfDirector::default_doItImpl)
    .define_method("do_it", &CallsSelf::doIt);

  std::string code = R"(class MySelf < CallsSelf
                          def do_it_impl(num)
                            num * 10
                          end
                        end

                        c = MySelf.new
                        Testing::do_it_on_pointer(c, 5))";

  Object result = m.module_eval(code);

  ASSERT_EQUAL(50, detail::From_Ruby<int>().convert(result.value()));
}

TESTCASE(director_allows_abstract_types_used_as_parameters_reference)
{
  Module m = define_module("Testing");
  m.define_module_function("do_it_on_ref", &doItOnReference);

  define_class<CallsSelf>("CallsSelf")
    .define_director<CallsSelfDirector>()
    .define_constructor(Constructor<CallsSelfDirector, Rice::Object>())
    .define_method("do_it_impl", &CallsSelfDirector::default_doItImpl)
    .define_method("do_it", &CallsSelf::doIt);

  std::string code = R"(class MySelf < CallsSelf
                          def do_it_impl(num)
                            num * 10
                          end
                        end

                        c = MySelf.new
                        Testing::do_it_on_ref(c, 3))";

  Object result = m.module_eval(code);

  ASSERT_EQUAL(30, detail::From_Ruby<int>().convert(result.value()));
}

namespace
{
  class Critter
  {
    public:
      virtual ~Critter() = default;
      virtual int legs() { return 4; }
      int getLegs() { return this->legs(); }

    private:
      int value_ = 99;
  };

  // Critter is not at the start of the object
  class CritterDirector : public Director, public Critter
  {
    public:
      CritterDirector(Object self) : Director(self) { }

      int legs() override
      {
        return detail::From_Ruby<int>().convert(getSelf().call("legs"));
      }

      int default_legs()
      {
        return Critter::legs();
      }
  };

  Critter* sameCritter(Critter* critter)
  {
    return critter;
  }

  int countLegs(Critter& critter)
  {
    return critter.getLegs();
  }

  Critter* wildCritter()
  {
    static Critter critter;
    return &critter;
  }

  void defineCritters(Module m)
  {
    define_class<Critter>("Critter")
      .define_director<CritterDirector>()
      .define_constructor(Constructor<CritterDirector, Object>())
      .define_method("legs", &CritterDirector::default_legs)
      .define_method("get_legs", &Critter::getLegs);

    m.define_module_function("same_critter", &sameCritter);
    m.define_module_function("count_legs", &countLegs);
    m.define_module_function("wild_critter", &wildCritter);

    std::string code = R"(
      class Sparrow < Critter
        def legs
          super - 2
        end
      end
    )";
    m.module_eval(code);
  }
}

TESTCASE(return_director)
{
  Module m = define_module("TestingCritters");
  defineCritters(m);

  std::string code = R"(
    bird = Sparrow.new
    same = same_critter(bird)
    GC.start
    [bird.legs, bird.get_legs, count_legs(bird), same.get_legs, count_legs(same), same.legs]
  )";
  Array result = m.module_eval(code);
  ASSERT_EQUAL("[2, 2, 2, 2, 2, 4]", result.inspect().c_str());
}

TESTCASE(call_director_method_on_other_object)
{
  Module m = define_module("TestingCritters");
  defineCritters(m);

  Object legs = m.module_eval("wild_critter.get_legs");
  ASSERT_EQUAL(4, detail::From_Ruby<int>().convert(legs));

  // C++ created this object, so it is not a Director
  ASSERT_EXCEPTION_CHECK(
    Exception,
    m.module_eval("wild_critter.legs"),
    ASSERT_EQUAL(rb_eTypeError, rb_class_of(ex.value()))
  );
}

namespace
{
  std::unique_ptr<Critter> savedCritter;

  void saveCritter(Critter* critter)
  {
    savedCritter.reset(critter);
  }
}

TESTCASE(directors_are_freed)
{
  Module m = define_module("TestingCritters");
  defineCritters(m);

  std::string code = R"(
    1000.times { Sparrow.new }
    3.times { GC.start }
    ObjectSpace.each_object(Sparrow).count
  )";
  Object count = m.module_eval(code);

  // A few birds can stay alive because there are still references to them on the stack
  ASSERT((detail::From_Ruby<int>().convert(count) < 50));
}

TESTCASE(director_owned_by_cpp)
{
  Module m = define_module("TestingCritters");
  defineCritters(m);
  m.define_module_function("save_critter", &saveCritter, Arg("critter").takeOwnership());

  std::string code = R"(
    def self.save
      save_critter(Sparrow.new)
      nil
    end

    save
    3.times { GC.start }
    1000.times { Object.new }
  )";
  m.module_eval(code);

  // C++ owns the bird, so its Ruby object has to stay alive
  ASSERT_EQUAL(2, savedCritter->getLegs());

  savedCritter.reset();
  rb_gc_start();
}
