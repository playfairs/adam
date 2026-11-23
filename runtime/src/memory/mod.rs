use std::alloc::{Layout, alloc as rust_alloc, alloc_zeroed, dealloc, realloc as rust_realloc};
use std::ptr;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Allocation {
    pub ptr: *mut u8,
    pub error: i32,
}

pub fn layout(size: usize, align: usize) -> Result<Layout, i32> {
    if size == 0 {
        return Layout::from_size_align(1, align.max(1))
            .map_err(|_| crate::abi::ATR_INVALID_ARGUMENT);
    }
    Layout::from_size_align(size, align).map_err(|_| crate::abi::ATR_INVALID_ARGUMENT)
}

pub fn alloc(size: usize, align: usize) -> *mut u8 {
    let Ok(layout) = layout(size, align) else {
        return ptr::null_mut();
    };
    unsafe { rust_alloc(layout) }
}

pub fn calloc(count: usize, size: usize, align: usize) -> *mut u8 {
    let Some(total) = count.checked_mul(size) else {
        return ptr::null_mut();
    };
    let Ok(layout) = layout(total, align) else {
        return ptr::null_mut();
    };
    unsafe { alloc_zeroed(layout) }
}

pub unsafe fn realloc(ptr: *mut u8, old_size: usize, new_size: usize, align: usize) -> *mut u8 {
    if ptr.is_null() {
        return alloc(new_size, align);
    }
    if new_size == 0 {
        unsafe { free(ptr, old_size, align) };
        return ptr::null_mut();
    }
    let Ok(old_layout) = layout(old_size, align) else {
        return ptr::null_mut();
    };
    let Ok(new_layout) = layout(new_size, align) else {
        return ptr::null_mut();
    };
    if new_layout.size() > isize::MAX as usize {
        return ptr::null_mut();
    }
    unsafe { rust_realloc(ptr, old_layout, new_layout.size()) }
}

pub unsafe fn free(ptr: *mut u8, size: usize, align: usize) {
    if ptr.is_null() {
        return;
    }
    if let Ok(layout) = layout(size, align) {
        unsafe { dealloc(ptr, layout) }
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn atr_memcpy(dst: *mut u8, src: *const u8, count: usize) -> *mut u8 {
    if dst.is_null() || src.is_null() {
        return ptr::null_mut();
    }
    unsafe { ptr::copy(dst, src as *mut u8, count) };
    dst
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn atr_memmove(dst: *mut u8, src: *const u8, count: usize) -> *mut u8 {
    if dst.is_null() || src.is_null() {
        return ptr::null_mut();
    }
    unsafe { ptr::copy(dst, src as *mut u8, count) };
    dst
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn atr_memcmp(left: *const u8, right: *const u8, count: usize) -> i32 {
    if left.is_null() || right.is_null() {
        return -1;
    }
    let mut index = 0;
    while index < count {
        let a = unsafe { *left.add(index) };
        let b = unsafe { *right.add(index) };
        if a != b {
            return if a < b { -1 } else { 1 };
        }
        index += 1;
    }
    0
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn atr_memset(dst: *mut u8, count: usize, value: u8) -> *mut u8 {
    if dst.is_null() {
        return ptr::null_mut();
    }
    unsafe { ptr::write_bytes(dst, value, count) };
    dst
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn allocates_and_frees_memory() {
        let ptr = alloc(64, 8);
        assert!(!ptr.is_null());
        unsafe { free(ptr, 64, 8) };
    }

    #[test]
    fn calloc_zeros_memory() {
        let ptr = calloc(4, 8, 8);
        assert!(!ptr.is_null());
        for index in 0..32 {
            assert_eq!(unsafe { *ptr.add(index) }, 0);
        }
        unsafe { free(ptr, 32, 8) };
    }

    #[test]
    fn rejects_overflowing_calloc() {
        assert!(calloc(usize::MAX, 2, 8).is_null());
    }

    #[test]
    fn copy_compare_and_fill() {
        let left = [1u8, 2, 3, 4];
        let mut right = [0u8; 4];
        unsafe {
            atr_memcpy(right.as_mut_ptr(), left.as_ptr(), 4);
            assert_eq!(atr_memcmp(left.as_ptr(), right.as_ptr(), 4), 0);
            atr_memset(right.as_mut_ptr(), 4, 7);
        }
        assert_eq!(right, [7, 7, 7, 7]);
    }
}
