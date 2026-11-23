ATR ABI
========

All stable runtime entry points use ``extern "C"`` and ``_atr_`` on macOS
linker symbol names. Atom-facing calls must use the ABI name without a
language-specific wrapper.

Allocation
----------

``atr_alloc(size, align) -> pointer``

``atr_calloc(count, size, align) -> pointer``

``atr_realloc(pointer, old_size, new_size, align) -> pointer``

``atr_free(pointer, size, align)``

I/O
---

``atr_write(fd, data, length) -> isize``

``atr_read(fd, data, length) -> isize``

Process
-------

``atr_argc() -> usize``

``atr_argv(index) -> *const char``

``atr_exit(code)``

Panic
-----

``atr_panic(message, length)`` terminates with code 255.

``atr_assert(condition, message, length)`` terminates when condition is zero.
