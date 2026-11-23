#[derive(Clone, Copy, Debug, Default)]
pub struct AtrRuntimeState {
    pub initialized: bool,
}

static RUNTIME_STATE: std::sync::Mutex<bool> = std::sync::Mutex::new(false);

#[unsafe(no_mangle)]
pub extern "C" fn atr_init() -> i32 {
    let Ok(mut initialized) = RUNTIME_STATE.lock() else {
        return crate::abi::ATR_INVALID_ARGUMENT;
    };
    if *initialized {
        return crate::abi::ATR_OK;
    }
    *initialized = true;
    crate::abi::ATR_OK
}

#[unsafe(no_mangle)]
pub extern "C" fn atr_shutdown(code: i32) {
    if let Ok(mut initialized) = RUNTIME_STATE.lock() {
        *initialized = false;
    }
    std::process::exit(code)
}
