{
  description = "ESP32 firmware development environment";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
  };

  outputs =
    { nixpkgs, ... }:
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
