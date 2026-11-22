Building Adam
=============

Requirements
------------

Native executable generation currently targets Apple Silicon macOS and uses
the system Apple SDK, Clang assembler, and linker. The project build uses C17,
Meson, and Ninja.

Meson
-----

Configure, compile, test, and install with:

.. code-block:: console

   meson setup builddir
   meson compile -C builddir
   meson test -C builddir --print-errorlogs
   meson install -C builddir

Use ``--buildtype release`` for an optimized build.

Just
----

The Just recipes provide common shortcuts: ``just build``, ``just release``,
``just run``, ``just test``, ``just check``, ``just fmt``, ``just clean``, and
``just install``.

Nix
---

On supported Apple Silicon systems, ``nix develop`` opens the development
shell, ``nix build`` builds Adam, ``nix run`` runs the compiler, and ``nix fmt``
formats C and Nix sources. Assembly source files are not currently committed;
if added, keep labels and directives at column zero and instructions indented
four spaces. The formatter deliberately does not rewrite assembly syntax.
Nix provides clang-format for C and ``nixfmt`` for Nix expressions.
