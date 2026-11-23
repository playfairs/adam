Building Adam
=============

Nox is the primary build and task runner:

.. code-block:: console

   nox task build
   nox task test
   nox task fmt
   nox task lint
   nox task release
   nox task install

Nix provides development and package workflows:

.. code-block:: console

   nix develop
   nix build
   nix run
   nix fmt
