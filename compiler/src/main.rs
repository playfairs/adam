mod backend;
mod diagnostics;
mod frontend;

use std::env;
use std::fs;
use std::path::{Path, PathBuf};
use std::process::{self, Command};

fn main() {
    let code = run(env::args().collect());
    process::exit(code);
}

struct Options {
    source: Option<String>,
    output: Option<PathBuf>,
}

fn parse_options(arguments: &[String]) -> Options {
    let mut source = None;
    let mut output = None;
    let mut index = 0;
    while index < arguments.len() {
        match arguments[index].as_str() {
            "-o" | "--output" => {
                index += 1;
                if let Some(value) = arguments.get(index) {
                    output = Some(PathBuf::from(value));
                }
            }
            value if value.starts_with('-') => {}
            value if source.is_none() => source = Some(value.to_string()),
            _ => {}
        }
        index += 1;
    }
    Options { source, output }
}

fn run(args: Vec<String>) -> i32 {
    if args.len() < 2 {
        print_help();
        return 0;
    }
    match args[1].as_str() {
        "--help" | "-h" => {
            print_help();
            0
        }
        "--version" | "-V" => {
            println!("Adam, The Atomic Compiler");
            println!("Adam 1.1");
            0
        }
        "build" | "run" | "check" | "emit-air" | "emit-asm" => {
            let command = args[1].as_str();
            let options = parse_options(&args[2..]);
            let source = options.source.unwrap_or_else(|| "main.atom".to_string());
            let path = resolve_source(Path::new(&source));
            if let Err(message) = validate_source_name(&path) {
                eprintln!("error: {message}");
                return 1;
            }
            match fs::read_to_string(&path) {
                Ok(text) => match frontend::compile(&text) {
                    Ok(module) => {
                        if let Err(message) = adam_air::validate(&module) {
                            eprintln!("{}: error: {}", path.display(), message);
                            return 1;
                        }
                        match command {
                            "check" => 0,
                            "emit-air" => {
                                print!("{module}");
                                0
                            }
                            "emit-asm" => match backend::emit_assembly(&module) {
                                Ok(assembly) => {
                                    print!("{assembly}");
                                    0
                                }
                                Err(message) => {
                                    eprintln!("{}: error: {}", path.display(), message);
                                    1
                                }
                            },
                            "build" | "run" => {
                                let has_custom_output = options.output.is_some();
                                let output =
                                    options.output.unwrap_or_else(|| default_output(&path));
                                match build_native(&path, &output, &module) {
                                    Ok(()) if command == "build" => 0,
                                    Ok(()) => {
                                        let executable = if command == "run" && !has_custom_output {
                                            let temporary = std::env::temp_dir()
                                                .join(format!("adam-{}", std::process::id()));
                                            if fs::rename(&output, &temporary).is_ok() {
                                                temporary
                                            } else {
                                                output.clone()
                                            }
                                        } else {
                                            output.clone()
                                        };
                                        let result = Command::new(&executable).status();
                                        if command == "run" && !has_custom_output {
                                            let _ = fs::remove_file(&executable);
                                            let _ = fs::remove_file(&output);
                                        }
                                        match result {
                                            Ok(status) => status.code().unwrap_or(255),
                                            Err(error) => {
                                                eprintln!(
                                                    "error: could not execute {}: {error}",
                                                    executable.display()
                                                );
                                                1
                                            }
                                        }
                                    }
                                    Err(message) => {
                                        eprintln!("{}: error: {}", path.display(), message);
                                        1
                                    }
                                }
                            }
                            _ => 1,
                        }
                    }
                    Err(diagnostic) => {
                        eprintln!(
                            "{}:{}:{}",
                            path.display(),
                            diagnostic.line,
                            diagnostic.column
                        );
                        eprintln!("error: {}", diagnostic.message);
                        1
                    }
                },
                Err(error) => {
                    eprintln!("{}: error: {error}", path.display());
                    1
                }
            }
        }
        other => {
            eprintln!("error: unknown command '{other}'");
            print_help();
            1
        }
    }
}

fn print_help() {
    println!("Adam, The Atomic Compiler");
    println!("Adam 1.1");
    println!();
    println!("Build and inspect Atom programs.");
    println!();
    println!("Usage:");
    println!("  adam <command> [options]");
    println!();
    println!("Commands:");
    println!("  build <file>       Compile a native executable");
    println!("  run <file>         Compile and run a program");
    println!("  check <file>       Validate a source file");
    println!("  emit-air <file>    Print the AIR intermediate representation");
    println!("  emit-asm <file>    Print ARM64 assembly");
    println!("  --version          Print the Adam version");
    println!("  --help             Show this help");
    println!();
    println!("Options:");
    println!("  -o, --output <path>  Set the native output path");
    println!();
    println!("Source extensions:");
    println!("  .atom  .atm");
}

fn resolve_source(path: &Path) -> PathBuf {
    if path.is_dir() {
        let atom = path.join("main.atom");
        if atom.exists() {
            return atom;
        }
        let atm = path.join("main.atm");
        if atm.exists() {
            return atm;
        }
    }
    path.to_path_buf()
}

fn validate_source_name(path: &Path) -> Result<(), String> {
    match path.extension().and_then(|extension| extension.to_str()) {
        Some("atom") | Some("atm") => Ok(()),
        _ => Err(format!(
            "source file '{}' must use .atom or .atm",
            path.display()
        )),
    }
}

fn default_output(path: &Path) -> PathBuf {
    path.with_extension("out")
}

fn resolve_runtime_library() -> Option<PathBuf> {
    let candidates = [
        "target/debug/libatom_runtime.a",
        "target/release/libatom_runtime.a",
        "target/debug/libatom_runtime.dylib",
        "target/release/libatom_runtime.dylib",
    ];
    candidates
        .iter()
        .map(PathBuf::from)
        .find(|candidate| candidate.is_file())
}

fn resolve_standard_library() -> Option<PathBuf> {
    let candidates = [
        "target/debug/libatom_standard.a",
        "target/release/libatom_standard.a",
        "target/debug/libatom_standard.dylib",
        "target/release/libatom_standard.dylib",
    ];
    candidates
        .iter()
        .map(PathBuf::from)
        .find(|candidate| candidate.is_file())
}

fn build_native(path: &Path, output: &Path, module: &adam_air::Module) -> Result<(), String> {
    let assembly = backend::emit_assembly(module)?;
    let assembly_path = path.with_extension("adam.s");
    fs::write(&assembly_path, assembly).map_err(|error| error.to_string())?;
    let runtime = resolve_runtime_library();
    let mut command = Command::new("clang");
    command
        .args(["-arch", "arm64", "-o"])
        .arg(output)
        .arg(&assembly_path);
    if let Some(runtime) = runtime.as_ref() {
        command.arg(runtime);
    }
    if let Some(standard) = resolve_standard_library().as_ref() {
        command.arg(standard);
    }
    let status = command
        .status()
        .map_err(|error| format!("could not run clang: {error}"))?;
    let _ = fs::remove_file(&assembly_path);
    if status.success() {
        Ok(())
    } else {
        Err(format!("native linker exited with status {}", status))
    }
}
