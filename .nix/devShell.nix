{ pkgs, noxPackage }:
pkgs.mkShell {
  packages = [
    pkgs.clang
    pkgs.clang-tools
    pkgs.nixfmt
    pkgs.lldb
    pkgs.gnumake
    pkgs.git
    noxPackage
  ];
  shellHook = ''
    printf '%s\n' "Adam development environment: The Atomic Compiler"
  '';
}
