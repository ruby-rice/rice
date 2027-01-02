# ModuleRegistry

```ruby
Rice::ModuleRegistry
```

`Rice::ModuleRegistry` provides access to all Ruby modules that have been defined with Rice. It is accessed through [Registries](registries.md).

Classes that wrap C++ classes are in the [TypeRegistry](type_registry.md) instead.

---

## Instance Methods

### modules → Array

Returns the list of Ruby modules defined by the extension.

**Returns:**

An Array of Ruby Module objects. The order is not defined. It includes modules defined by Rice, such as `Rice` and `Std`.

```ruby
registry = Rice::Registries.instance.modules
registry.modules.each do |mod|
  puts mod.name
end
```

---

## Example

Module functions are singleton methods, so use the singleton class of the module to look them up in the [NativeRegistry](native_registry.md):

```ruby
registries = Rice::Registries.instance

registries.modules.modules.sort_by(&:name).each do |mod|
  functions = registries.natives.native_functions(mod.singleton_class)
  puts "#{mod.name}: #{functions.map(&:name).join(", ")}"
end
```

---

## See Also

* [Registries](registries.md) - Entry point for accessing registries
* [TypeRegistry](type_registry.md) - Registry of wrapped C++ types
* [NativeRegistry](native_registry.md) - Registry of wrapped C++ functions and methods
