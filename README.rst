Adam, The Atomic Compiler
====

Adam is the first small compiler for Atom, a low-level language with typed
integer locals, functions, arithmetic instructions, and explicit returns.
The compiler is written in C17 and emits Apple ARM64 assembly for the system
assembler and linker.

Build
-----

On Apple Silicon, enter the Nix development environment or install Meson,
Ninja, and a C17 compiler:

.. code-block:: console

   nix develop
   just build
   just test

Compile a first program
-----------------------

Save this as ``main.atm``:

.. code-block:: atom

   fn main() -> i32 {
       i32 left = 7;
       i32 right = 3;
       add left, right;
       ret left;
   }

Build and run it with:

.. code-block:: console

   adam build main.atm
   ./main

The executable returns status code ``10``. See ``docs/language.rst`` for the
supported language and integer rules.
