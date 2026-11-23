use std::fs;
use std::process::Command;

#[test]
fn atom_and_atm_sources_are_accepted() {
    let directory = std::env::temp_dir();
    for extension in ["atom", "atm"] {
        let source = directory.join(format!("adam_integration.{extension}"));
        fs::write(&source, "fn main() -> i32 { return 7; }").expect("write source");
        let status = Command::new(env!("CARGO_BIN_EXE_adam"))
            .arg("check")
            .arg(&source)
            .status()
            .expect("run Adam");
        assert!(status.success());
        let _ = fs::remove_file(source);
    }
}

#[test]
fn check_rejects_undefined_variables() {
    let source = std::env::temp_dir().join("adam_undefined.atom");
    fs::write(&source, "fn main() -> i32 { return missing; }").expect("write source");
    let status = Command::new(env!("CARGO_BIN_EXE_adam"))
        .arg("check")
        .arg(&source)
        .status()
        .expect("run Adam");
    assert!(!status.success());
    let _ = fs::remove_file(source);
}
