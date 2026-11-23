pub mod abi;
pub mod diagnostics;
pub mod io;
pub mod lifecycle;
pub mod memory;
pub mod panic;
pub mod platform;
pub mod process;

pub use abi::*;

#[unsafe(no_mangle)]
pub extern "C" fn atr_alloc(size: usize, align: usize) -> *mut u8 {
    memory::alloc(size, align)
}

#[unsafe(no_mangle)]
pub extern "C" fn atr_calloc(count: usize, size: usize, align: usize) -> *mut u8 {
    memory::calloc(count, size, align)
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn atr_realloc(
    ptr: *mut u8,
    old_size: usize,
    new_size: usize,
    align: usize,
) -> *mut u8 {
    unsafe { memory::realloc(ptr, old_size, new_size, align) }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn atr_free(ptr: *mut u8, size: usize, align: usize) {
    unsafe { memory::free(ptr, size, align) }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn atr_panic(message: *const u8, length: usize) -> ! {
    unsafe { panic::panic(message, length) }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn atr_write(fd: i32, data: *const u8, length: usize) -> isize {
    unsafe { io::write(fd, data, length) }
}

#[unsafe(no_mangle)]
pub extern "C" fn atr_exit(code: i32) {
    std::process::exit(code)
}

#[unsafe(no_mangle)]
pub extern "C" fn atr_argc() -> usize {
    std::env::args_os().count()
}
