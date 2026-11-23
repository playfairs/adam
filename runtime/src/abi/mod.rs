pub type AtrStatus = i32;
pub type AtrSize = usize;
pub type AtrAddress = *mut u8;
pub type AtrError = i32;

pub const ATR_OK: AtrStatus = 0;
pub const ATR_INVALID_ARGUMENT: AtrError = 1;
pub const ATR_ALLOCATION_FAILED: AtrError = 2;
pub const ATR_OVERFLOW: AtrError = 3;
pub const ATR_INVALID_UTF8: AtrError = 4;
