Building Adam
=============

Requirements
------------

Native executable generation currently targets Apple Silicon macOS and uses
the system Apple SDK, Clang assembler, and linker. The project build uses C17,
and Nox. Enter ``nix develop`` to get Nox and the C toolchain.

Nox
---

Configure and build the project, run tests, or check a source file with:

.. code-block:: console

   nox setup build
   nox build build
   nox task test
   nox task check

Use ``nox task release`` for an optimized build and ``nox task install`` to
install Adam.

Nix
---

On supported Apple Silicon systems, ``nix develop`` opens the development
shell, ``nix build`` builds Adam, ``nix run`` runs the compiler, and ``nix fmt``
formats C and Nix sources. Assembly source files are not currently committed;
if added, keep labels and directives at column zero and instructions indented
four spaces. The formatter deliberately does not rewrite assembly syntax.
Nix provides clang-format for C and ``nixfmt`` for Nix expressions.
