{ pkgs, noxPackage }:
assert pkgs.stdenv.hostPlatform.system == "aarch64-darwin";
pkgs.stdenv.mkDerivation {
  pname = "adam";
  version = "1.1.0";
  src = ../.;
  nativeBuildInputs = [ noxPackage pkgs.rustc pkgs.cargo pkgs.clang ];
  buildPhase = ''
    runHook preBuild
    nox task release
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
    cp target/release/adam "$out/bin/adam"
    runHook postInstall
  '';
  meta = {
    description = "Adam 1.1 - The Atomic Compiler";
    platforms = [ "aarch64-darwin" ];
    mainProgram = "adam";
  };
}
