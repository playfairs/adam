use std::io::{Read, Write};
use std::ptr;

pub unsafe fn write(fd: i32, data: *const u8, length: usize) -> isize {
    if data.is_null() && length != 0 {
        return -1;
    }
    let bytes = if length == 0 {
        &[]
    } else {
        unsafe { std::slice::from_raw_parts(data, length) }
    };
    let result = match fd {
        1 => std::io::stdout().write_all(bytes),
        2 => std::io::stderr().write_all(bytes),
        _ => Err(std::io::Error::new(
            std::io::ErrorKind::InvalidInput,
            "invalid file descriptor",
        )),
    };
    match result {
        Ok(()) => length as isize,
        Err(_) => -1,
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn atr_read(fd: i32, data: *mut u8, length: usize) -> isize {
    if data.is_null() && length != 0 {
        return -1;
    }
    let mut buffer = if length == 0 {
        Vec::new()
    } else {
        vec![0u8; length]
    };
    let result = match fd {
        0 => std::io::stdin().read(&mut buffer),
        _ => Err(std::io::Error::new(
            std::io::ErrorKind::InvalidInput,
            "invalid file descriptor",
        )),
    };
    match result {
        Ok(count) => {
            if count > 0 {
                unsafe { ptr::copy_nonoverlapping(buffer.as_ptr(), data, count) };
            }
            count as isize
        }
        Err(_) => -1,
    }
}
