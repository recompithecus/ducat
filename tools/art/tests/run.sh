#!/usr/bin/env -S nix --extra-experimental-features "nix-command flakes" shell nixpkgs#bash nixpkgs#coreutils --command bash
# Unit tests of the art harness on synthetic sprites. Run on a build host (aka), never on zao:
#   ssh simon@aka 'cd <copy of the tree>/tools/art && timeout 300 tests/run.sh'
set -euo pipefail
cd "$(dirname "$0")/.."
expr='with import (builtins.getFlake "nixpkgs") {}; python3.withPackages (p: [ p.pillow p.numpy p.pytest ])'
exec nix --extra-experimental-features "nix-command flakes" shell --impure --expr "$expr" \
  --command python3 -B -m pytest -q -p no:cacheprovider tests "$@"
