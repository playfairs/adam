{ pkgs }:
pkgs.writeShellApplication {
  name = "adam-format";
  runtimeInputs = [
    pkgs.rustfmt
    pkgs.nixfmt
  ];
  text = ''
    cargo fmt --all
    find . -type f -name '*.nix' -not -path './result/*' -print0 |
      xargs -0 -r nixfmt
  '';
}
