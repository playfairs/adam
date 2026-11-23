Compiler Design
===============

The compiler uses a small sequence of independent components.

Frontend
--------

The lexer recognizes Atom tokens and records byte offsets, lines, and columns.
The parser builds a syntax tree for functions, block-scoped statements,
precedence-aware expressions, and control flow. Semantic analysis resolves
functions and local variables, infers ``let`` binding types, checks
mutability, expression and pointer types, conditions, definite initialization,
loop transfers, and return paths.

Atomic Intermediate Representation
----------------------------------

AIR stores function bodies as typed instructions with expression trees and
nested conditional and loop bodies. Its data model contains no target
registers or ARM-specific instructions.

See ``docs/air.rst`` for AIR's structures, lowering behavior, and current
limits.

ARM64 backend
-------------

The backend emits AArch64 assembly, assigns each local a stack slot, emits
branches, loops, and typed pointer loads and stores, passes up to eight
arguments in the platform argument registers, and uses the platform link
register for calls. Adam
invokes Clang to assemble and link the generated code into a native macOS
executable. No custom assembler, linker, optimizer, or register allocator is
included.
