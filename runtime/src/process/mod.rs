use std::os::raw::c_char;

#[unsafe(no_mangle)]
pub extern "C" fn atr_argv(index: usize) -> *const c_char {
    let args: Vec<_> = std::env::args_os().collect();
    if index >= args.len() {
        return std::ptr::null();
    }
    std::ffi::CString::new(args[index].to_string_lossy().as_bytes())
        .map(|value| value.into_raw())
        .unwrap_or(std::ptr::null_mut())
}
