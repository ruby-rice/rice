#include "unittest.hpp"
#include "embed_ruby.hpp"
#include <rice/rice.hpp>

using namespace Rice;

TESTSUITE(Keep_Alive_No_Wrapper);

namespace
{
  class Animal
  {
    public:
      Animal(char const * name) : name_(name) {}
      char const * getName() { return name_; }
      virtual ~Animal() = default;
    private:
      char const * name_;
  };

  class Zoo
  {
    public:
      static inline int count = 0;

      Zoo(void)
      {
        count++;
        pets_.push_back(new Animal("Bear"));
        pets_.push_back(new Animal("Tiger"));
        pets_.push_back(new Animal("Lion"));
      }

      ~Zoo()
      {
        count--;
        for(auto pet : pets_)
        {
         delete pet;
        }
        pets_.clear();
      }

    Object getPets(void)
    {
      Array pets;
      for(auto p: pets_)
      {
        pets.push(p, false);
      }
      return pets;
    }

    Object getPetsByName(void)
    {
      Hash pets;
      for(auto p: pets_)
      {
        pets[String(p->getName())] = p;
      }
      return pets;
    }

    int petCount(void)
    {
      return (int)pets_.size();
    }

    private:
      std::vector<Animal*> pets_;
  };
}

SETUP(Keep_Alive_No_Wrapper)
{
  embed_ruby();
}

TEARDOWN(Keep_Alive_No_Wrapper)
{
  rb_gc_start();
}

TESTCASE(test_keep_alive_no_wrapper)
{
  define_class<Animal>("Animal")
    .define_constructor(Constructor<Animal, char const *>())
    .define_method("get_name", &Animal::getName);

  define_class<Zoo>("Zoo")
    .define_constructor(Constructor<Zoo>())
    .define_method("get_pets", &Zoo::getPets, Return().keepAlive())
    .define_method("get_pets_by_name", &Zoo::getPetsByName, Return().keepAlive())
    .define_method("pet_count", &Zoo::petCount, Return().keepAlive());

  // The pets in arrays and hashes keep their zoo alive
  Module m = define_module("TestingModule");
  Array pets = m.module_eval(R"(pets = 100.times.map { Zoo.new.get_pets.last }
                                pets += 100.times.map { Zoo.new.get_pets_by_name["Lion"] }
                                GC.start
                                pets)");
  ASSERT_EQUAL(200, pets.size());
  ASSERT_EQUAL(200, Zoo::count);

  Object names = m.instance_eval("Zoo.new.get_pets.map(&:get_name)");
  ASSERT_EQUAL(R"(["Bear", "Tiger", "Lion"])", names.inspect().str());

  // Integers cannot keep a zoo alive
  ASSERT_EXCEPTION_CHECK(
    Exception,
    m.module_eval("Zoo.new.pet_count"),
    ASSERT_EQUAL("wrong argument type Integer (expected wrapped C++ object)",
                 ex.what())
  );
}
