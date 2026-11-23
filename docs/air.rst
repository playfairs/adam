AIR
===

AIR is implemented in the standalone ``adam-air`` Rust crate. Adam depends on
AIR, but AIR has no dependency on Atom syntax or the Adam compiler.

AIR represents typed values, constants, basic blocks, calls, control flow,
loads, stores, arithmetic, comparisons, and returns. Every basic block must
end in a terminator.

View AIR with ``adam emit-air main.atom``.

AIR provides constant folding, dead-code elimination, and unreachable-block
elimination passes through the ``adam-air`` API.
