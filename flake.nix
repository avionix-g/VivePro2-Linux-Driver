{
  description = "VIVE Pro 2 support for linux";
  inputs = {
    nixpkgs.url = "github:nixos/nixpkgs/release-26.05";
    flake-utils.url = "github:numtide/flake-utils";
    rust-overlay = {
      url = "github:oxalica/rust-overlay";
      inputs.nixpkgs.follows = "nixpkgs";
    };
  };
  outputs =
    {
      nixpkgs,
      flake-utils,
      rust-overlay,
      ...
    }:
    flake-utils.lib.eachDefaultSystem (
      system:
      let
        pkgs = import nixpkgs {
          inherit system;
          overlays = [
            rust-overlay.overlays.default
          ];
        };
        rust = pkgs.rust-bin.fromRustupToolchainFile ./rust-toolchain.toml;
        sewer =
          with pkgs.pkgsStatic;
          rustPlatform.buildRustPackage {
            pname = "sewer";
            version = "0.1.0";
            src = fetchFromGitHub {
              owner = "CertainLach";
              repo = "sewer";
              rev = "fb0d054e53e2afd4c64232318495e5351b446330";
              hash = "sha256-2S2JXKLbRQsrQmt25djj/x284NXqPSGJjybDe9Uw7ZM=";
            };
            cargoHash = "sha256-D76DjJW77RY1vsi5QAjm5LGmS8rzYZefMDWm90qaa28=";
            doCheck = false;
          };
      in
      rec {
        kernelPatches = [
          {
            name = "drm-edid-non-desktop";
            patch = ./kernel-patches/0001-drm-edid-non-desktop.patch;
          }
          {
            name = "drm-edid-type-7-timings";
            patch = ./kernel-patches/0002-drm-edid-type-7-timings.patch;
          }
          {
            name = "drm-edid-dsc-bpp-parse";
            patch = ./kernel-patches/0003-drm-edid-dsc-bpp-parse.patch;
          }
          {
            name = "drm-amd-dsc-bpp-apply";
            patch = ./kernel-patches/0004-drm-amd-dsc-bpp-apply.patch;
          }
        ];
        packages =
          let
            version = "0.1.0";
            src = builtins.path {
              path = ./.;
              filter = path: type: baseNameOf path != "flake.nix";
            };
            cargoLock = {
              lockFile = ./Cargo.lock;
              outputHashes = {
                "pelite-0.10.0" = "sha256-Pzm8OKWuU8/9xEMvVsVARCrJ2qljHwECB410HoUb3MA=";
                "champagne-0.1.1" = "sha256-8TTt3eYE7ikCQNoB3fRQh3ZGICsd4tolkFPJa9Oweh8=";
              };
            };
          in
          {
            driver-vivevr =
              with pkgs;
              rustPlatform.buildRustPackage {
                inherit version src cargoLock;
                pname = "vivepro2-driver-vivevr";
                nativeBuildInputs = [ pkg-config ];
                buildInputs = [
                  udev
                  dbus.dev
                ];
              };

            driver-vivevr-release =
              with pkgs;
              stdenv.mkDerivation {
                inherit version src;
                pname = "vivepro2-driver-vivevr-release";
                installPhase = ''
                  cp -r $src/dist/ $out/
                  chmod u+w -R $out
                  cp ${packages.driver-vivevr}/lib/libdriver_vivevr.so $out/bin/linux64/driver_viveVR.so
                  mkdir $out/tools
                  cp ${sewer}/bin/sewer $out/tools/
                '';
                patchPhase = "true";
                fixupPhase = "true";
              };
            diag =
              with pkgs;
              let
                python = python3.withPackages (p: [
                  p.numpy
                  p.pillow
                  p.scipy
                ]);
                # vrclient.so from the SteamVR runtime dlopens these.
                vrclientLibs = "${
                  lib.makeLibraryPath [
                    libglvnd
                    util-linuxMinimal
                  ]
                }:/run/opengl-driver/lib";
              in
              stdenv.mkDerivation {
                inherit version;
                pname = "vivepro2-diag";
                src = ./diag;
                nativeBuildInputs = [
                  makeWrapper
                  python
                ];
                buildInputs = [ openvr ];
                buildPhase = ''
                  for t in vrdump vsync overlay; do
                    $CXX -O2 -std=c++17 -o $t $t.cpp -lopenvr_api
                  done
                  python3 patterns.py patterns
                '';
                installPhase = ''
                  mkdir -p $out/bin $out/libexec $out/share
                  cp vrdump vsync overlay *.py $out/libexec/
                  cp -r patterns $out/share/
                  for t in vrdump vsync; do
                    makeWrapper $out/libexec/$t $out/bin/vp2-$t --prefix LD_LIBRARY_PATH : ${vrclientLibs}
                  done
                  # SteamVR's container can't read the Nix store; serve patterns from the user's cache.
                  makeWrapper ${writeShellScript "vp2-overlay" ''
                    set -eu
                    dir=''${XDG_CACHE_HOME:-$HOME/.cache}/vivepro2-diag
                    mkdir -p "$dir"
                    install -m644 "$PATTERNS/''${1:?usage: vp2-overlay maddox-r|maddox-l|target|probe}.png" "$dir/"
                    exec "$OVERLAY" "$dir/$1.png" 10
                  ''} $out/bin/vp2-overlay \
                    --set PATTERNS $out/share/patterns --set OVERLAY $out/libexec/overlay \
                    --prefix LD_LIBRARY_PATH : ${vrclientLibs}
                  makeWrapper ${python}/bin/python3 $out/bin/vp2-measure --add-flags "-E $out/libexec/measure.py"
                  install -m755 capture.sh $out/libexec/capture.sh
                  makeWrapper $out/libexec/capture.sh $out/bin/vp2-capture --prefix PATH : ${
                    lib.makeBinPath [
                      drm_info
                      jq
                      ffmpeg-full
                      coreutils
                      gnugrep
                      gnused
                    ]
                  }
                '';
              };

            driver-vivevr-release-tar-zstd =
              with pkgs;
              stdenv.mkDerivation {
                inherit (packages.driver-vivevr-release) version pname;
                unpackPhase = "true";
                patchPhase = "true";
                fixupPhase = "true";
                installPhase = ''
                  mkdir $out/
                  cd ${packages.driver-vivevr-release}
                  tar -cv * | ${pkgs.zstd}/bin/zstd -9 > $out/driver.tar.zst
                '';
              };
          };
        devShells = {
          default = pkgs.mkShell {
            nativeBuildInputs = with pkgs; [
              rust
              cargo-edit
              pkg-config
              lld
              dbus.dev
              udev
              sewer
            ];
            LD_LIBRARY_PATH = "${pkgs.dbus.lib}/lib";
          };
        };
        devShell = devShells.default;
      }
    );
}
