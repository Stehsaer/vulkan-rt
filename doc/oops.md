# Ooooops!

- [Default Move Assignment Messes Up Dependencies](#default-move-assignment-messes-up-dependencies)
  - [Explanation](#explanation)
  - [Rule](#rule)

## Default Move Assignment Messes Up Dependencies

Default move assignment moves the dependency before the dependent.

### Explanation

```cpp
struct Foo
{
    A a;
    B b;
};
```

where

```
self.a = std::move(other.a); // self.a reaches EOL
self.b = std::move(other.b); // its dependency self.a goes EOL before it, Oops!
```

### Rule

When one member depends on another member in the same class/struct:

- For those with user-defined constructors, DON'T declare default move assignment
- When using these classes/structs, DON'T move-assign
