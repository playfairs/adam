use std::process;

pub unsafe fn panic(message: *const u8, length: usize) -> ! {
    let text = if message.is_null() {
        "unknown Atom runtime panic".to_string()
    } else {
        let bytes = unsafe { std::slice::from_raw_parts(message, length) };
        String::from_utf8_lossy(bytes).into_owned()
    };
    eprintln!("Atom runtime panic\n  message: {text}");
    process::exit(255)
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn atr_assert(condition: i32, message: *const u8, length: usize) {
    if condition == 0 {
        unsafe { panic(message, length) }
    }
}
