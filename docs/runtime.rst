ATR Runtime
===========

ATR is the native runtime for compiled Atom programs. It provides memory
allocation, byte-oriented I/O, process information, lifecycle operations,
diagnostics, and panic termination. ATR is independent from Adam and AIR.

Compiled executables may call ATR through stable ``extern "C"`` symbols. ATR
does not parse Atom source, generate machine code, or interpret AIR.

Runtime ABI
-----------

ATR exports symbols with an ``atr_`` prefix:

.. code-block:: text

   atr_alloc
   atr_calloc
   atr_realloc
   atr_free
   atr_memcpy
   atr_memmove
   atr_memcmp
   atr_memset
   atr_panic
   atr_assert
   atr_write
   atr_read
   atr_exit
   atr_init
   atr_shutdown
   atr_argc
   atr_argv

Pointer and size values are Rust ABI-compatible ``usize`` or raw pointers at
the native boundary. String pointers describe byte data with an explicit
length and are not required to be NUL-terminated. ATR does not own caller
memory except for process argument values allocated by ATR.

Memory
------

``atr_alloc`` returns a suitably aligned pointer or null on failure.
``atr_calloc`` multiplies count and element size with overflow checking.
``atr_realloc`` preserves allocation semantics and returns null for invalid
layouts or failed reallocation. ``atr_free`` requires the original size and
alignment used by the allocation.

ATR uses no garbage collector and does not infer object lifetimes. Raw
pointers obtained from ATR remain caller-owned until freed. All unsafe ATR
operations require valid, non-overlapping pointers unless the operation
explicitly provides moving or overlapping semantics.

Panic and exit behavior
-----------------------

ATR panic and assertion failures write a diagnostic to standard error and
terminate the process with exit code 255. ATR does not implement exception
unwinding or promise automatic cleanup during a panic.

I/O
---

ATR byte I/O uses file descriptors 0 for standard input, 1 for standard output,
and 2 for standard error. Partial write and read behavior is reported as an
``isize`` result; negative values indicate failure.
