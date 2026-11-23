ATR Memory
==========

ATR allocation follows explicit layout ownership:

* ``size`` and ``align`` determine the Rust ``Layout``.
* Alignment must be a power of two.
* Zero-sized requests use a valid one-byte layout.
* Count and byte-size multiplication must not overflow.
* Reallocation does not copy a size that exceeds the destination.
* Freeing requires the original allocation size and alignment.

The ABI operations ``atr_memcpy``, ``atr_memmove``, ``atr_memcmp``, and
``atr_memset`` operate on byte pointers. Callers must establish pointer
validity, bounds, and overlap requirements before invoking them.
