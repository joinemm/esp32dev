{
  description = "ESP32 firmware development environment";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
    treefmt-nix = {
      url = "github:numtide/treefmt-nix";
      inputs.nixpkgs.follows = "nixpkgs";
    };
  };

  outputs =
    { nixpkgs, treefmt-nix, ... }:
    let
      system = "x86_64-linux";
      pkgs = import nixpkgs { inherit system; };
      compileCommands = pkgs.writeShellApplication {
        name = "compile-commands";
        runtimeInputs = with pkgs; [
          git
          platformio
        ];
        text = ''
          repo_root=$(git rev-parse --show-toplevel)
          cd "$repo_root"

          shopt -s nullglob
          status=0
          for config in lib/*/platformio.ini projects/*/platformio.ini; do
            pio run -d "''${config%/platformio.ini}" -t compiledb || status=1
          done
          exit "$status"
        '';
      };
    in
    {
      formatter.${system} = treefmt-nix.lib.mkWrapper pkgs {
        projectRootFile = "flake.nix";

        programs = {
          clang-format.enable = true;
          deno.enable = true;
          jsonfmt.enable = true;
          nixfmt.enable = true;
          shfmt = {
            enable = true;
            indent_size = 2;
          };
        };

        settings.formatter.deno = {
          includes = pkgs.lib.mkForce [
            "*.md"
            "*.markdown"
          ];
          options = [
            "--indent-width=2"
            "--use-tabs=false"
          ];
        };
      };

      devShells.${system}.default = pkgs.mkShell {
        packages = with pkgs; [
          platformio
          clang-tools
          python3
          git
          picocom
          compileCommands
        ];

        shellHook = ''
          export PLATFORMIO_CORE_DIR="$PWD/.platformio"
          export CLANGD_FLAGS="''${CLANGD_FLAGS:-} --query-driver=$PLATFORMIO_CORE_DIR/packages/toolchain-*/bin/*-elf-g++,$PLATFORMIO_CORE_DIR/packages/toolchain-*/bin/*-elf-gcc"
        '';
      };
    };
}
