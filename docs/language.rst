Atom Language
=============

Atom source files use the ``.atm`` extension. The initial implementation
supports ``i32`` and ``i64``, functions, local declarations, assignments,
arithmetic instructions, calls, and returns.

Grammar
-------

The grammar below omits whitespace between tokens:

.. code-block:: text

   program       = function+
   function      = "fn" identifier "(" parameters? ")" "->" type
                   "{" statement* "}"
   parameters    = parameter ("," parameter)*
   parameter     = type identifier
   type          = "i32" | "i64"
   statement     = declaration | assignment | arithmetic | return
   declaration   = type identifier ("=" value)? ";"
   assignment    = identifier "=" value ";"
   arithmetic    = operation identifier "," value ";"
   operation     = "add" | "sub" | "mul" | "div"
   return        = "ret" value ";"
   value         = integer | identifier | call
   call          = identifier "(" arguments? ")"
   arguments     = value ("," value)*

Integer literals are decimal and may have a leading minus sign. Values may be
local variables or direct function calls. Arithmetic is expressed only with
the four instructions; general infix operators and control flow are not part
of this version. Every function must end with exactly one final return.
Declarations are function-scoped, cannot shadow another local, and may be
initialized later by assignment. A local must be initialized before it is read.
The entry function is ``fn main() -> i32`` and takes no parameters.

Types and arithmetic
--------------------

Function arguments, assignments, arithmetic operands, and returns must have
matching integer types. Integer literals can initialize either integer type
when the value is in range. ``i32`` values range from -2147483648 through
2147483647; ``i64`` values use the signed 64-bit range.

``add``, ``sub``, and ``mul`` operate at the destination width and wrap using
two's-complement arithmetic. ``div`` is signed division truncated toward zero.
Constant division by zero is a compile-time error. A runtime zero divisor
executes an ARM64 breakpoint instruction and terminates abnormally. Signed
minimum divided by -1 wraps to the signed minimum, matching ARM64 ``sdiv``.

Functions may have at most eight parameters. Calls use the Apple ARM64
convention. There are no implicit integer conversions, global variables,
strings, branches, loops, pointers, or runtime library.
