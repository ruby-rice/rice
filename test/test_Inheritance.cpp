#include <assert.h> 

#include "unittest.hpp"
#include "embed_ruby.hpp"

#include <rice/rice.hpp>
#include <rice/stl.hpp>

using namespace Rice;

TESTSUITE(Inheritance);

namespace
{
  class Processor;
}

namespace
{
  enum class NotificationType
  {
    Email,
    Push
  };

  class Notification
  {
  public:
    virtual ~Notification() = default;
    virtual std::string message() = 0;
  };

  class EmailNotification : public Notification
  {
    std::string message() override
    {
      return "Email";
    }
  };

  class PushNotification : public Notification
  {
    std::string message() override
    {
      return "Push";
    }
  };

  Notification* makeNotification(NotificationType type)
  {
    switch (type)
    {
    case NotificationType::Email:
      return new EmailNotification();
      break;

    case NotificationType::Push:
      return new PushNotification();

    default:
      return nullptr; // Will never happen but makes compiler happy
    }
  }

  std::string processNotification(Notification* notification)
  {
    return notification->message();
  }
}

Enum<NotificationType> createNotificationEnum()
{
  return define_enum<NotificationType>("NotificationType")
    .define_value("Email", NotificationType::Email)
    .define_value("Push", NotificationType::Push);
}

SETUP(Inheritance)
{
  embed_ruby();
  static Enum<NotificationType> NotificationEnum = createNotificationEnum();

  Data_Type<Notification>::unbind();
  Data_Type<EmailNotification>::unbind();
  Data_Type<PushNotification>::unbind();
}

TEARDOWN(Inheritance)
{
  Data_Type<Processor>::unbind();
  rb_gc_start();
}

TESTCASE(return_base_pointer)
{
  Class rcNotification = define_class<Notification>("Notification");

  Class rcEmailNotification = define_class<EmailNotification, Notification>("EmailNotification")
    .define_constructor(Constructor<PushNotification>());

  Class rcPushNotification = define_class<PushNotification, Notification>("PushNotification")
    .define_constructor(Constructor<PushNotification>());

  define_global_function("make_notification", &makeNotification);

  Module m = define_module("Testing");

  Object notification = m.module_eval("make_notification(NotificationType::Email)");
  String temp = notification.class_of().name();
  std::string temp2 = detail::From_Ruby<std::string>().convert(temp);

  ASSERT(rb_obj_is_kind_of(notification, rcNotification));
  ASSERT(rb_obj_is_kind_of(notification, rcEmailNotification));
  ASSERT(!rb_obj_is_kind_of(notification, rcPushNotification));
  ASSERT(rb_obj_is_instance_of(notification, rcEmailNotification));

  notification = m.module_eval("make_notification(NotificationType::Push)");
  ASSERT(rb_obj_is_kind_of(notification, rcNotification));
  ASSERT(!rb_obj_is_kind_of(notification, rcEmailNotification));
  ASSERT(rb_obj_is_kind_of(notification, rcPushNotification));
  ASSERT(rb_obj_is_instance_of(notification, rcPushNotification));
}

TESTCASE(base_pointer_method_call)
{
  Class rcNotification = define_class<Notification>("Notification")
    .define_method("message", &Notification::message);

  Class rcEmailNotification = define_class<EmailNotification, Notification>("EmailNotification")
    .define_constructor(Constructor<EmailNotification>());

  Class rcPushNotification = define_class<PushNotification, Notification>("PushNotification")
    .define_constructor(Constructor<PushNotification>());

  Module m = define_module("Testing");

  Object message = m.module_eval(R"(notification = EmailNotification.new
                                    notification.message)");
  ASSERT_EQUAL("Email", detail::From_Ruby<std::string>().convert(message));

  message = m.module_eval(R"(notification = PushNotification.new
                             notification.message)");
  ASSERT_EQUAL("Push", detail::From_Ruby<std::string>().convert(message));
}

TESTCASE(base_pointer_function_argument)
{
  Class rcNotification = define_class<Notification>("Notification")
    .define_method("message", &Notification::message);

  Class rcEmailNotification = define_class<EmailNotification, Notification>("EmailNotification")
    .define_constructor(Constructor<EmailNotification>());

  Class rcPushNotification = define_class<PushNotification, Notification>("PushNotification")
    .define_constructor(Constructor<PushNotification>());

  define_global_function("process_notification", &processNotification);

  Module m = define_module("Testing");
  Object message = m.module_eval(R"(notification = EmailNotification.new
                                    process_notification(notification))");
  ASSERT_EQUAL("Email", detail::From_Ruby<std::string>().convert(message));

  message = m.module_eval(R"(notification = PushNotification.new
                             process_notification(notification))");
  ASSERT_EQUAL("Push", detail::From_Ruby<std::string>().convert(message));
}

TESTCASE(module_base_pointer_method_call)
{
  Module mInheritance = define_module("Inheritance");

  Class rcNotification = define_class_under<Notification>(mInheritance, "Notification")
    .define_method("message", &Notification::message);

  Class rcEmailNotification = define_class_under<EmailNotification, Notification>(mInheritance, "EmailNotification")
    .define_constructor(Constructor<EmailNotification>());

  Class rcPushNotification = define_class_under<PushNotification, Notification>(mInheritance, "PushNotification")
    .define_constructor(Constructor<PushNotification>());

  Module m = define_module("Testing");

  Object message = m.module_eval(R"(notification = Inheritance::EmailNotification.new
                                    notification.message)");
  ASSERT_EQUAL("Email", detail::From_Ruby<std::string>().convert(message));

  message = m.module_eval(R"(notification = Inheritance::PushNotification.new
                             notification.message)");
  ASSERT_EQUAL("Push", detail::From_Ruby<std::string>().convert(message));
}

namespace
{
  class Processor
  {
  public:
    Processor(Notification* notification) : notification_(notification)
    {
    }

    std::string process()
    {
      return notification_->message();
    }

  private:
    Notification* notification_;
  };
}

TESTCASE(base_pointer_constructor)
{
  Class rcNotification = define_class<Notification>("Notification");

  Class rcEmailNotification = define_class<EmailNotification, Notification>("EmailNotification")
    .define_constructor(Constructor<PushNotification>());

  Class rcPushNotification = define_class<PushNotification, Notification>("PushNotification")
    .define_constructor(Constructor<PushNotification>());

  Class rcProcessor = define_class<Processor, Notification>("Processor")
    .define_constructor(Constructor<Processor, Notification*>())
    .define_method("process", &Processor::process);

  Module m = define_module("Testing");

  Object result = m.module_eval(R"(notification = PushNotification.new
                                        processor = Processor.new(notification)
                                        processor.process)");
  ASSERT_EQUAL("Push", detail::From_Ruby<std::string>().convert(result));
}

namespace
{
  class Engine
  {
  public:
    int power() { return this->power_; }

  private:
    int power_ = 11;
  };

  class Stereo
  {
  public:
    int volume() { return this->volume_; }
    void setVolume(int value) { this->volume_ = value; }

  private:
    int volume_ = 22;
  };

  // Stereo is not at the start of a Sedan
  class Sedan : public Engine, public Stereo
  {
  public:
    int seats() { return this->seats_; }

  private:
    int seats_ = 33;
  };

  // Stereo is not at the start of a Pickup because Pickup has a virtual table and Stereo does not
  class Pickup : public Stereo
  {
  public:
    virtual ~Pickup() = default;
    virtual int axles() { return 44; }
  };

  class HeavyPickup : public Pickup
  {
  };

  int volumeOf(Stereo& radio)
  {
    return radio.volume();
  }

  void defineVehicles()
  {
    define_class<Stereo>("Stereo")
      .define_method("volume", &Stereo::volume)
      .define_method("volume=", &Stereo::setVolume);
    define_class<Sedan, Stereo>("Sedan")
      .define_constructor(Constructor<Sedan>())
      .define_method("seats", &Sedan::seats);
    define_class<Pickup, Stereo>("Pickup")
      .define_constructor(Constructor<Pickup>())
      .define_method("axles", &Pickup::axles);
    define_class<HeavyPickup, Pickup>("HeavyPickup")
      .define_constructor(Constructor<HeavyPickup>());
  }
}

TESTCASE(base_class_not_first)
{
  defineVehicles();
  define_shared_ptr<Sedan>("SedanPointer");
  Module m = define_module("TestingVehicles");
  m.define_module_function("volume_of", &volumeOf);
  m.define_module_function("copy_sedan", [](Sedan& sedan) -> Sedan { return sedan; });

  std::string code = R"(
    [Sedan.new, copy_sedan(Sedan.new), Pickup.new, HeavyPickup.new, Std::SedanPointer.new(Sedan.new)].map do |vehicle|
      before = volume_of(vehicle)
      vehicle.volume = 5
      [before, vehicle.volume]
    end
  )";
  Array result = m.module_eval(code);
  ASSERT_EQUAL("[[22, 5], [22, 5], [22, 5], [22, 5], [22, 5]]", result.inspect().c_str());

  result = m.module_eval("[Sedan.new.seats, Pickup.new.axles, HeavyPickup.new.axles]");
  ASSERT_EQUAL("[33, 44, 44]", result.inspect().c_str());
}

namespace
{
  class Swimmer
  {
  public:
    virtual ~Swimmer() = default;
    int depth() { return 55 + this->offset_; }

  private:
    int offset_ = 0;
  };

  class Flyer
  {
  public:
    virtual ~Flyer() { destroyed++; }
    int height() { return this->height_; }

    static inline int destroyed = 0;

  private:
    int height_ = 66;
  };

  class Duck : public Swimmer, public Flyer
  {
  public:
    int age() { return this->age_; }

  private:
    int age_ = 77;
  };

  Duck duck;
}

TESTCASE(return_base_class_not_first)
{
  define_class<Flyer>("Flyer")
    .define_method("height", &Flyer::height);
  define_class<Duck, Flyer>("Duck")
    .define_constructor(Constructor<Duck>())
    .define_method("age", &Duck::age);

  Module m = define_module("TestingFlyers");
  m.define_module_function("flyer_pointer", []() -> Flyer* { return &duck; });
  m.define_module_function("flyer_reference", []() -> Flyer& { return duck; });
  m.define_module_function("create_flyer", []() -> Flyer* { return new Duck(); }, Return().takeOwnership());

  std::string code = R"(
    [flyer_pointer, flyer_reference, create_flyer, Duck.new].map { |flyer| [flyer.class.name, flyer.height, flyer.age] }.uniq
  )";
  Array result = m.module_eval(code);
  ASSERT_EQUAL("[[\"Duck\", 66, 77]]", result.inspect().c_str());

  // The same object is found no matter which of its classes C++ returns
  detail::Registries::instance.instances.mode = detail::InstanceRegistry::Mode::All;
  m.define_module_function("duck_pointer", []() -> Duck* { return &duck; });
  Object same = m.module_eval("flyer = flyer_pointer; duck_pointer.equal?(flyer)");
  detail::Registries::instance.instances.mode = detail::InstanceRegistry::Mode::Owned;
  ASSERT_EQUAL(Qtrue, same.value());

  Flyer::destroyed = 0;
  m.module_eval(R"(
    100.times { create_flyer }
    3.times { GC.start }
  )");
  ASSERT((Flyer::destroyed > 90));
}
