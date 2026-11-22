{ pkgs }:
pkgs.writeShellApplication {
  name = "adam-format";
  runtimeInputs = [
    pkgs.findutils
    pkgs.clang-tools
    pkgs.nixfmt
  ];
  text = ''
    find . -type f \( -name '*.c' -o -name '*.h' \) \
      -not -path './builddir/*' -not -path './result/*' -print0 |
      xargs -0 -r clang-format -i
    find . -type f -name '*.nix' -not -path './result/*' -print0 |
      xargs -0 -r nixfmt
  '';
}
