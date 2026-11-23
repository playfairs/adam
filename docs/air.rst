AIR: Atomic Intermediate Representation
=======================================

AIR is Adam's internal, typed representation of an Atom program. It is the
handoff between frontend analysis and target-specific code generation. AIR
belongs to Adam; it is not a separate language or a user-facing assembly
format.

Compilation pipeline
--------------------

.. code-block:: text

   Atom source (.atom / .atm)
             |
             v
           Lexer
             |
             v
           Parser
             |
             v
     Semantic analysis
             |
             v
            AIR
             |
             v
       ARM64 backend
             |
             v
      Generated assembly
             |
             v
     Clang assembles and links
             |
             v
      Native macOS executable

The lexer tokenizes source and records locations. The parser builds the syntax
tree. Semantic analysis resolves names and checks types, initialization, and
control flow. Adam then lowers the validated tree into AIR. The ARM64 backend
translates AIR to assembly, and Clang produces the executable.

The ``check`` command stops after semantic analysis. ``build`` lowers to AIR,
generates ARM64 assembly, and invokes Clang. ``emit-asm`` follows the same
lowering and code-generation path but writes the assembly instead of linking
an executable.

Representation
--------------

``AdamAirProgram`` contains functions. Each ``AdamAirFunction`` records its
name, return type, typed parameters, local-variable types, and an ordered list
of instructions. Parameters and locals are referred to by numeric local
indices; source variable names are not retained in AIR. Source locations are
carried on AIR expressions and instructions.

Instructions include local declarations and assignments, the legacy
destination-based arithmetic operations, call statements, pointer stores,
returns, conditionals, loops, ``break``, and ``continue``. ``if`` branches and
loop bodies contain nested instruction lists rather than explicit basic
blocks.

Values in expressions are represented by typed expression trees. Expression
kinds include integer and boolean literals, local references, function calls,
binary operations, unary negation and logical not, address-of, and pointer
dereference. For example, the source:

.. code-block:: atom

   fn add(i32 a, i32 b) -> i32 {
       return a + b;
   }

   fn main() -> i32 {
       return add(2, 3);
   }

has a function record with two ``i32`` parameters referring to local indices
0 and 1, an ``i32`` return type, and one return instruction. That instruction
contains a typed binary-add expression whose two operands are typed references
to those local indices. The complete program also has a ``main`` function
record containing the call and return for ``add``.

Adam currently has no textual AIR formatter or ``emit-air`` command. The
description above is conceptual, based on the actual ``AdamAirProgram``,
``AdamAirFunction``, ``AdamAirInstruction``, and ``AdamAirExpression``
structures; it is not a serialized AIR syntax.

Role in code generation
-----------------------

AIR retains Atom-level types and operations without assigning machine
registers or embedding ARM64 instructions. The ARM64 backend assigns stack
slots to locals, places function arguments according to the Apple ARM64
calling convention, and translates operations to instructions such as
``add``, comparisons, branches, loads, and stores. A return value is placed in
the platform return register before the function epilogue.

This separation means a backend for another architecture could consume the
same AIR instead of changing the Atom parser or semantic analysis. Such a
backend would still need to define its own data layout, calling convention,
instruction selection, and executable-generation path. Adam currently
implements only the Apple ARM64 backend; x86-64 output is not available.

Current scope
-------------

AIR is a compact tree-structured instruction representation. It is not SSA,
does not contain explicit basic blocks, and currently has no optimization
passes, register allocator, or target-independent data-layout model. Those
capabilities should not be inferred from AIR's role in the pipeline.

The public overview at https://atom-lang.org/air describes the same design.
