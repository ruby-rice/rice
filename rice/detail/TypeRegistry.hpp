#ifndef Rice__TypeRegistry__hpp_
#define Rice__TypeRegistry__hpp_

#include <optional>
#include <unordered_map>
#include <set>
#include <regex>


/* The type registry keeps track of all C++ types wrapped by Rice. When a native function returns 
   an instance of a class/struct we look up its type to verity that it has been registered. 
   
   We have to do this to support C++ inheritance. If a C++ function returns a pointer/reference
   to an Abstract class, the actual returned object will be a Child class. However, all we know
   from the C++ method signature is that it is an Absract class - thus the need for a registry.*/

namespace Rice::detail
{
  class TypeRegistry
  {
  public:
    template <typename T>
    void add(VALUE klass, rb_data_type_t* rbType);

    template <typename T>
    void remove();

    template <typename T>
    bool isDefined();

    template <typename T>
    std::pair<VALUE, rb_data_type_t*> getType();

    template <typename T>
    bool verify();
      
    template <typename T>
    std::pair<VALUE, rb_data_type_t*> figureType(const T& object);

    // Returns the address of the whole object that data points to. For example:
    //
    //   class Dog : public Named, public Animal {};
    //   Animal* create() { return new Dog(); }
    //
    //   Dog object:  [ Named | Animal ]
    //                ^       ^
    //                Dog*    Animal*
    //
    // If Dog is bound to Ruby, then figureType returns the type for Dog, so Rice creates a Ruby Dog. That needs
    // the Dog*, but data is the Animal*, which points to the middle of the Dog. So this returns the Dog*.
    //
    // If Dog is not bound to Ruby, then figureType returns the type for Animal and this returns data unchanged.
    template <typename T>
    void* figureAddress(T* data, rb_data_type_t* rbType);

    // Validate types and throw if any types are unverified
    void validateTypes();

    // Clear unverified types. This is mostly for unit tests
    void clearUnverifiedTypes();

    // API for access from Ruby
    VALUE klasses();

  private:
    template <typename T>
    std::type_index key();

    std::optional<std::pair<VALUE, rb_data_type_t*>> lookup(std::type_index typeIndex);
    void raiseUnverifiedType(const std::string& typeName);

    std::unordered_map<std::type_index, std::pair<VALUE, rb_data_type_t*>> registry_{};
    std::set<std::type_index> unverified_{};
  };
}

#endif // Rice__TypeRegistry__hpp_
