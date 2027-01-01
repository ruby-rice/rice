namespace Rice
{
  inline Arg::Arg(std::string name) : name(name)
  {
  }

  template<typename Arg_Type>
  inline Arg& Arg::operator=(Arg_Type val)
  {
    this->defaultValue_ = val;
    return *this;
  }

  //! Check if this Arg has a default value associated with it
  inline bool Arg::hasDefaultValue() const
  {
    return this->defaultValue_.has_value();
  }

  //! Return a reference to the default value associated with this Arg
  /*! \return the type saved to this Arg
    */
  template<typename Arg_Type>
  inline Arg_Type Arg::defaultValue()
  {
    return std::any_cast<Arg_Type>(this->defaultValue_);
  }

  inline Arg& Arg::keepAlive()
  {
    this->isKeepAlive_ = true;
    return *this;
  }

  inline bool Arg::isKeepAlive() const
  {
    return this->isKeepAlive_;
  }

  inline Arg& Arg::setValue()
  {
    isValue_ = true;
    return *this;
  }

  inline bool Arg::isValue() const
  {
    return isValue_;
  }

  inline Arg& Arg::setOpaque()
  {
    isOpaque_ = true;
    return *this;
  }

  inline bool Arg::isOpaque() const
  {
    return isOpaque_;
  }

  inline Arg& Arg::takeOwnership()
  {
    this->isOwner_ = true;
    return *this;
  }

  inline bool Arg::isOwner()
  {
    return this->isOwner_;
  }

  inline ArgBuffer::ArgBuffer(std::string name) : Arg(name)
  {
  }

  template<typename Arg_Type>
  inline ArgBuffer& ArgBuffer::operator=(Arg_Type val)
  {
    Arg::operator=(std::move(val));
    return *this;
  }

  inline ArgBuffer& ArgBuffer::keepAlive()
  {
    Arg::keepAlive();
    return *this;
  }

  inline ArgBuffer& ArgBuffer::setValue()
  {
    Arg::setValue();
    return *this;
  }

  inline ArgBuffer& ArgBuffer::setOpaque()
  {
    Arg::setOpaque();
    return *this;
  }

  inline ArgBuffer& ArgBuffer::takeOwnership()
  {
    Arg::takeOwnership();
    return *this;
  }
} // Rice
