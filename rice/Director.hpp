#ifndef Rice__Director__hpp_
#define Rice__Director__hpp_

namespace Rice
{
  /**
   * A Director works exactly as a SWIG %director works (thus the name).
   * You use this class to help build proxy classes so that polymorphism
   * works from C++ into Ruby. See the main README for how this class works.
   */
  class Director
  {
    public:
      //! Construct new Director. Needs the Ruby object so that the
      //  proxy class can call methods on that object.
      Director(Object self);

      virtual ~Director() = default;

      //! Raise a ruby exception when a call comes through for a pure virtual method
      /*! If a Ruby script calls 'super' on a method that's otherwise a pure virtual
       *  method, use this method to throw an exception in this case.
       */
      [[noreturn]]
      void raisePureVirtual() const;

      //! Get the Ruby object linked to this C++ instance
      Object getSelf() const;

      //! Rice calls this when Ruby gives ownership of this object to C++
      void keepSelfAlive();

    private:

      // The Ruby object related to the instance of this class. If Ruby owns this instance then
      // it is deleted together with the Ruby object, so the Ruby object does not need to be kept
      // alive. Doing so would mean that neither of them is ever freed.
      VALUE self_;

      // If C++ owns this instance, then this keeps the Ruby object alive until C++ deletes the instance
      Pin pin_;

  };
}
#endif // Rice__Director__hpp_
