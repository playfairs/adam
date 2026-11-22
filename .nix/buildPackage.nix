{ pkgs }:
assert pkgs.stdenv.hostPlatform.system == "aarch64-darwin";
pkgs.stdenv.mkDerivation {
  pname = "adam";
  version = "0.1.0";
  src = ../.;
  nativeBuildInputs = with pkgs; [
    meson
    ninja
  ];
  mesonFlags = [ "-Dbuild_tests=true" ];
  doCheck = true;
  meta = {
    description = "The Atomic Compiler";
    platforms = [ "aarch64-darwin" ];
    mainProgram = "adam";
  };
}
