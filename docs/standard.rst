Atom Standard Library
=====================

Atom programs import standard library modules with D-style import declarations:

.. code-block:: atom

   import std.io;
   import std.math;
   import std.memory;

   fn main() -> i32 {
       io.println("Hello from Atom!");
       let result = math.max(10, 20);
       let ptr = memory.alloc(64);
       memory.free(ptr);
       return 0;
   }

I/O
---

``std.io.print`` and ``std.io.println`` write byte strings through ATR.
``std.io.eprintln`` writes to standard error. String arguments use pointer and
length values across the native ABI.

Mathematics
-----------

``std.math`` provides absolute value, minimum, maximum, square, saturating
power, and clamp operations for integer values.

Memory
------

``std.memory.alloc`` and ``std.memory.realloc`` use ATR allocation. Callers
must retain allocation size and alignment ownership and call
``std.memory.free`` for allocated memory.

Strings
-------

String literals are immutable byte strings with an explicit length. ATR and
the standard library do not expose Rust ``String`` values across compiled
Atom boundaries.

Process
-------

``std.process.argc`` exposes the native process argument count.
``std.process.exit`` terminates with an explicit exit code.
