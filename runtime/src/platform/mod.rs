#[cfg(target_os = "macos")]
pub mod macos {
    pub fn platform_name() -> &'static str {
        "macOS"
    }
}

#[cfg(not(target_os = "macos"))]
pub mod macos {
    pub fn platform_name() -> &'static str {
        "unsupported"
    }
}
