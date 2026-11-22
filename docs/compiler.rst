Compiler Design
===============

The compiler uses a small sequence of independent components.

Frontend
--------

The lexer recognizes Atom tokens and records byte offsets, lines, and columns.
The parser builds a direct syntax tree for functions and statements. Semantic
analysis resolves functions and local variables, checks types and definite
initialization, and enforces the entry-point and return rules.

Atomic Intermediate Representation
----------------------------------

AIR stores function bodies as a flat sequence of typed declarations,
assignments, arithmetic instructions, and returns. Its data model contains no
target registers or ARM-specific instructions.

ARM64 backend
-------------

The backend emits AArch64 assembly, assigns each local a stack slot, passes up
to eight integer arguments in the platform argument registers, and uses the
platform link register for calls. Adam invokes Clang to assemble and link the
generated code into a native macOS executable. No custom assembler, linker,
optimizer, or register allocator is included.
