Atom Language
=============

Atom is a human-readable, low-level systems programming language inspired by C
and D. Its syntax uses explicit types, familiar expressions, and structured
control flow, while retaining typed pointers and direct memory access for
low-level work. ARM64 is Adam's current code-generation target, not the
language's surface syntax.

Atom source files use either the ``.atom`` or ``.atm`` extension. The current
implementation supports signed and unsigned 8-, 16-, 32-, and 64-bit integers,
``bool`` and ``void``, functions, block-scoped locals, arithmetic and boolean
expressions, conditionals, loops, and returns.

Grammar
-------

The grammar below omits whitespace between tokens:

.. code-block:: text

   program       = function+
   function      = "fn" identifier "(" parameters? ")" "->" return_type
                   "{" statement* "}"
   parameters    = parameter ("," parameter)*
   parameter     = value_type identifier | "mut"? identifier ":" value_type
   scalar_type   = "i8" | "i16" | "i32" | "i64"
                   | "u8" | "u16" | "u32" | "u64" | "bool"
   value_type    = scalar_type | scalar_type "*"
   return_type   = value_type | "void"
   statement     = declaration | let_declaration | assignment
                   | dereference_assignment
                   | call_statement | return
                   | conditional | loop | "break;" | "continue;"
   declaration   = value_type identifier ("=" expression)? ";"
   let_declaration = "let" "mut"? identifier (":" value_type)?
                     ("=" expression)? ";"
   assignment    = identifier ("=" | "+=" | "-=" | "*=" | "/=")
                   expression ";"
   dereference_assignment = "*" unary "=" expression ";"
   call_statement = call ";"
   return        = "return" expression? ";"
   conditional   = "if" "(" expression ")" block
                   ("else" block)?
   loop          = "while" "(" expression ")" block
   block         = "{" statement* "}"
   expression    = logical_or
   logical_or    = logical_and ("||" logical_and)*
   logical_and   = equality ("&&" equality)*
   equality      = comparison (("==" | "!=") comparison)*
   comparison    = additive (("<" | "<=" | ">" | ">=") additive)?
   additive      = multiplicative (("+" | "-") multiplicative)*
   multiplicative = unary (("*" | "/") unary)*
   unary         = ("-" | "!" | "*") unary | "&" identifier | primary
   primary       = integer | "true" | "false" | identifier | call
                   | "(" expression ")"
   call          = identifier "(" arguments? ")"
   arguments     = expression ("," expression)*

Integer literals are decimal. Expressions support variables, direct function
calls, unary negation, address-of, dereference, parentheses, and the four
arithmetic operators. ``*`` and ``/`` bind more tightly than ``+`` and ``-``;
operators at each level associate left to right. Every function must return on
every control-flow path; non-void functions return a value. Declarations are
block-scoped and may shadow locals from outer blocks. A local must be
initialized before it is read or its address is taken. The entry function is
``fn main() -> i32`` and takes no parameters.

``let`` bindings are immutable unless declared with ``let mut``. A binding's
type may be written after its name (``let mut count: i32 = 0;``) or inferred
from its initializer (``let result = sum(2, 3);``). An uninitialized ``let``
binding must have an explicit type and be mutable; it must be assigned before
it is read. The earlier type-first local syntax remains mutable for
compatibility. Function parameters accept both ``i32 value`` and
``value: i32`` forms. Parameters using the name-first form are immutable
unless prefixed with ``mut``; type-first parameters remain mutable for
compatibility.

Types and arithmetic
--------------------

Function arguments, assignments, and returns must have matching types.
Arithmetic operators require matching integer types. Integer literals take
their type from the surrounding expression or declaration when possible.
Signed types use the usual two's-complement ranges: ``i8`` is -128 through 127,
``i16`` is -32768 through 32767, ``i32`` is -2147483648 through 2147483647,
and ``i64`` is -9223372036854775808 through 9223372036854775807. Unsigned
types range from zero through their width's maximum: ``u8`` through 255,
``u16`` through 65535, ``u32`` through 4294967295, and ``u64`` through
18446744073709551615. An integer literal takes its type from context when
available; otherwise it defaults to ``i64``.
``bool`` values are ``true`` or ``false``. Comparisons produce ``bool``;
``&&``, ``||``, and ``!`` operate on boolean expressions. Conditions in
``if`` and ``while`` must have type ``bool``. Integer and boolean types are
not implicitly converted. ``void`` functions do not return a value and are
only valid as call statements.

Pointer types use one ``*`` after a scalar type, such as ``i32*`` or ``bool*``.
The address-of operator ``&`` accepts a local variable, ``*pointer`` loads its
pointee, and ``*pointer = value;`` stores a value of the matching type.
Pointers do not support arithmetic, casts, null values, or ``void*``. Adam
does not check pointer lifetimes or memory validity: dereferencing an invalid
or expired address has undefined behavior, and pointers to locals must not be
used after their function returns. Equality and inequality compare pointers of
the same type; pointer ordering comparisons are not supported.

Addition, subtraction, and multiplication wrap at the integer width. Division
uses signed or unsigned semantics according to the operand type; signed
division truncates toward zero. Constant division by zero is a compile-time
error. A runtime zero divisor executes an ARM64 breakpoint instruction and
terminates abnormally. Signed minimum divided by -1 wraps to the signed
minimum, matching ARM64 ``sdiv``.

Compound assignments ``+=``, ``-=``, ``*=``, and ``/=`` are integer-only and
require a mutable destination.

For source compatibility, Adam continues to accept the older destination-style
arithmetic instructions and ``ret``. New programs should use infix arithmetic
expressions and ``return``.

Functions may have at most eight parameters. Calls use the Apple ARM64
convention. ``break`` and ``continue`` are valid only inside ``while`` loops.
The language does not yet include globals, strings, a ``for`` loop, inline
assembly, or a runtime library.
