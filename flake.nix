{
  description = "Adam, The Atomic Compiler";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixpkgs-unstable";

  outputs =
    { self, nixpkgs }:
    let
      systems = [ "aarch64-darwin" ];
      forAllSystems = nixpkgs.lib.genAttrs systems;
      packages = forAllSystems (
        system:
        let
          pkgs = import nixpkgs { inherit system; };
          adam = import ./.nix/buildPackage.nix { inherit pkgs; };
        in
        {
          default = adam;
          adam = adam;
        }
      );
    in
    {
      packages = packages;
      apps = forAllSystems (
        system:
        let
          package = packages.${system}.default;
        in
        {
          default = {
            type = "app";
            program = "${package}/bin/adam";
            meta.description = "The Atomic Compiler";
          };
        }
      );
      devShells = forAllSystems (
        system:
        let
          pkgs = import nixpkgs { inherit system; };
        in
        {
          default = import ./.nix/devShell.nix { inherit pkgs; };
        }
      );
      formatter = forAllSystems (
        system:
        let
          pkgs = import nixpkgs { inherit system; };
        in
        import ./.nix/formatter.nix { inherit pkgs; }
      );
      checks = packages;
    };
}
