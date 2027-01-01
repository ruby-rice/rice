#ifndef Rice__Return__hpp_
#define Rice__Return__hpp_

namespace Rice
{
  //! Helper for defining Return argument of a method

  class Return: public Arg
  {
  public:
    Return();
    Return& keepAlive() override;
    Return& setValue() override;
    Return& setOpaque() override;
    Return& takeOwnership() override;
  };

  class ReturnBuffer : public Return
  {
  public:
    ReturnBuffer& keepAlive() override;
    ReturnBuffer& setValue() override;
    ReturnBuffer& setOpaque() override;
    ReturnBuffer& takeOwnership() override;
  };
} // Rice

#endif // Rice__Return__hpp_
