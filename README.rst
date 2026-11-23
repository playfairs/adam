Adam, The Atomic Compiler
====

Atom is a human-readable, low-level systems programming language inspired by C
and D. It has signed and unsigned 8-, 16-, 32-, and 64-bit integers, booleans,
void functions, typed pointers to local variables, familiar expressions,
conditionals, and loops. Adam is its first compiler.
Atom source files can use either the ``.atom`` or ``.atm`` extension. The
compiler is written in C17 and emits Apple ARM64 assembly for the system
assembler and linker.

Build
-----

On Apple Silicon, enter the Nix development environment, which provides Nox
and a C17 compiler:

.. code-block:: console

   nix develop
   nox setup build
   nox build build
   nox task test

Compile a first program
-----------------------

Save this as ``main.atom``:

.. code-block:: atom

   fn sum(left: i32, right: i32) -> i32 {
       return left + right;
   }

   fn main() -> i32 {
       let mut result: i32 = (10 + 5) * 2 / 3;
       result += sum(5, 5) - 10;
       return result;
   }

Build and run it with:

.. code-block:: console

   adam run main.atom
   adam run
   adam run .

The directory forms look for ``main.atom`` first, then ``main.atm``. The
program returns status code ``10``. The ``.atm`` extension and older source
syntax remain supported for compatibility. See ``docs/language.rst`` for the
supported language and integer rules.
