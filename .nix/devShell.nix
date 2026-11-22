{ pkgs }:
pkgs.mkShell {
  packages = with pkgs; [
    clang
    clang-tools
    meson
    ninja
    just
    nixfmt
    lldb
    gnumake
    git
  ];
  shellHook = ''
    printf '%s\n' "Adam development environment: The Atomic Compiler"
  '';
}
