Adam 1.1
=========

**Adam 1.1** is being replaced by **`Bram 2.1 <https://github.com/playfairs/bram>`_**, the second-generation Atomic Compiler.

`Bram 2.1`_ is the second generation Atomic Compiler for Atom

.. _Bram 2.1: https://github.com/playfairs/bram

Adam is the first-generation compiler for the Atom systems programming language.

Atom source files use either ``.atom`` or ``.atm``.

Adam 1.1 is a Rust workspace containing the Adam executable, the standalone
AIR intermediate representation library, the Atom runtime, and the Atom
standard library.

Build
-----

Use Nox for project workflows:

.. code-block:: console

   nox task build
   nox task test
   nox task release

Direct Cargo workflows are also available:

.. code-block:: console

   cargo build --workspace
   cargo test --workspace

Use
---

.. code-block:: console

   adam check main.atom
   adam emit-air main.atom
   adam emit-asm main.atom
   adam build main.atom
   adam run main.atom

Example
-------

.. code-block:: atom

   fn add(a: i32, b: i32) -> i32 {
       return a + b;
   }

   fn main() -> i32 {
       let mut value: i32 = 10;
       value += add(5, 3);
       return value;
   }
