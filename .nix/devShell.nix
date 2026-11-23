{ pkgs, noxPackage }:
pkgs.mkShell {
  packages = [
    pkgs.rustc
    pkgs.cargo
    pkgs.rustfmt
    pkgs.clippy
    pkgs.clang
    pkgs.lldb
    pkgs.git
    noxPackage
  ];
  shellHook = ''
    printf '%s\n' "Adam 1.1 development environment: The Atomic Compiler"
  '';
}
