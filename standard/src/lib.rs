use std::ffi::c_char;

unsafe fn bytes(ptr: *const c_char, length: usize) -> &'static [u8] {
    if ptr.is_null() {
        &[]
    } else {
        unsafe { std::slice::from_raw_parts(ptr.cast::<u8>(), length) }
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn atom_std_io_println(ptr: *const c_char, length: i64) -> i32 {
    let data = unsafe { bytes(ptr, length as usize) };
    let result = unsafe { atom_runtime::atr_write(1, data.as_ptr(), data.len()) };
    if result >= 0 {
        unsafe { atom_runtime::atr_write(1, b"\n".as_ptr(), 1) };
        0
    } else {
        1
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn atom_std_io_print(ptr: *const c_char, length: i64) -> i32 {
    let data = unsafe { bytes(ptr, length as usize) };
    if unsafe { atom_runtime::atr_write(1, data.as_ptr(), data.len()) } >= 0 {
        0
    } else {
        1
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn atom_std_io_eprintln(ptr: *const c_char, length: i64) -> i32 {
    let data = unsafe { bytes(ptr, length as usize) };
    if unsafe { atom_runtime::atr_write(2, data.as_ptr(), data.len()) } >= 0 {
        unsafe { atom_runtime::atr_write(2, b"\n".as_ptr(), 1) };
        0
    } else {
        1
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn atom_std_math_abs(value: i64) -> i64 {
    value.abs()
}

#[unsafe(no_mangle)]
pub extern "C" fn atom_std_math_min(left: i64, right: i64) -> i64 {
    left.min(right)
}

#[unsafe(no_mangle)]
pub extern "C" fn atom_std_math_max(left: i64, right: i64) -> i64 {
    left.max(right)
}

#[unsafe(no_mangle)]
pub extern "C" fn atom_std_math_square(value: i64) -> i64 {
    value.saturating_mul(value)
}

#[unsafe(no_mangle)]
pub extern "C" fn atom_std_math_power(mut base: i64, mut exponent: u32) -> i64 {
    let mut result = 1i64;
    while exponent > 0 {
        if exponent & 1 == 1 {
            result = result.saturating_mul(base);
        }
        base = base.saturating_mul(base);
        exponent >>= 1;
    }
    result
}

#[unsafe(no_mangle)]
pub extern "C" fn atom_std_math_clamp(value: i64, minimum: i64, maximum: i64) -> i64 {
    value.max(minimum).min(maximum)
}

#[unsafe(no_mangle)]
pub extern "C" fn atom_std_memory_alloc(size: usize) -> *mut u8 {
    atom_runtime::atr_alloc(size, 8)
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn atom_std_memory_free(ptr: *mut u8, size: usize) {
    unsafe { atom_runtime::atr_free(ptr, size, 8) };
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn atom_std_memory_realloc(
    ptr: *mut u8,
    old_size: usize,
    new_size: usize,
) -> *mut u8 {
    unsafe { atom_runtime::atr_realloc(ptr, old_size, new_size, 8) }
}

#[unsafe(no_mangle)]
pub extern "C" fn atom_std_strings_length(ptr: *const c_char, length: i64) -> i64 {
    if ptr.is_null() { 0 } else { length }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn atom_std_strings_equal(
    left: *const c_char,
    left_length: i64,
    right: *const c_char,
    right_length: i64,
) -> i32 {
    if left_length != right_length {
        return 0;
    }
    let left = unsafe { bytes(left, left_length as usize) };
    let right = unsafe { bytes(right, right_length as usize) };
    i32::from(left == right)
}

#[unsafe(no_mangle)]
pub extern "C" fn atom_std_process_argc() -> i64 {
    atom_runtime::atr_argc() as i64
}

#[unsafe(no_mangle)]
pub extern "C" fn atom_std_process_exit(code: i32) {
    atom_runtime::atr_exit(code)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn math_exports_work() {
        assert_eq!(atom_std_math_abs(-20), 20);
        assert_eq!(atom_std_math_min(3, 8), 3);
        assert_eq!(atom_std_math_max(3, 8), 8);
        assert_eq!(atom_std_math_square(9), 81);
        assert_eq!(atom_std_math_clamp(15, 3, 10), 10);
    }

    #[test]
    fn memory_export_allocates_and_frees() {
        let pointer = atom_std_memory_alloc(64);
        assert!(!pointer.is_null());
        unsafe { atom_std_memory_free(pointer, 64) };
    }
}
