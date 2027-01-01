#include <any>

namespace Rice
{
  inline Return::Return(): Arg("Return")
  {
  }

  inline Return& Return::keepAlive()
  {
    Arg::keepAlive();
    return *this;
  }

  inline Return& Return::setValue()
  {
    Arg::setValue();
    return *this;
  }

  inline Return& Return::setOpaque()
  {
    Arg::setOpaque();
    return *this;
  }

  inline Return& Return::takeOwnership()
  {
    Arg::takeOwnership();
    return *this;
  }

  inline ReturnBuffer& ReturnBuffer::keepAlive()
  {
    Return::keepAlive();
    return *this;
  }

  inline ReturnBuffer& ReturnBuffer::setValue()
  {
    Return::setValue();
    return *this;
  }

  inline ReturnBuffer& ReturnBuffer::setOpaque()
  {
    Return::setOpaque();
    return *this;
  }

  inline ReturnBuffer& ReturnBuffer::takeOwnership()
  {
    Return::takeOwnership();
    return *this;
  }
}  // Rice
