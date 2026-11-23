{ pkgs, noxPackage }:
assert pkgs.stdenv.hostPlatform.system == "aarch64-darwin";
pkgs.stdenv.mkDerivation {
  pname = "adam";
  version = "0.1.0";
  src = ../.;
  nativeBuildInputs = [ noxPackage ];
  buildPhase = ''
    runHook preBuild
    nox setup build --release
    nox build build
    runHook postBuild
  '';
  doCheck = true;
  checkPhase = ''
    runHook preCheck
    nox task test
    runHook postCheck
  '';
  installPhase = ''
    runHook preInstall
    mkdir -p "$out/bin"
    cp build/release/adam/adam "$out/bin/adam"
    runHook postInstall
  '';
  meta = {
    description = "The Atomic Compiler";
    platforms = [ "aarch64-darwin" ];
    mainProgram = "adam";
  };
}
