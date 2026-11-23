Atom Language
=============

Atom is a statically typed, native systems programming language. Adam 1.1
supports ``.atom`` and ``.atm`` source files.

Functions use typed parameters and return values:

.. code-block:: atom

   fn add(a: i32, b: i32) -> i32 {
       return a + b;
   }

Mutable variables use ``let mut``:

.. code-block:: atom

   let mut value: i32 = 10;
   value += 5;

Loops support ``while``, ``for``, ``loop``, ``break``, and ``continue``.
Hexadecimal literals use ``0x`` and binary literals use ``0b``.

Supported types include ``i8``, ``i16``, ``i32``, ``i64``, ``u8``, ``u16``,
``u32``, ``u64``, ``f32``, ``f64``, ``bool``, ``str``, and ``void``.
