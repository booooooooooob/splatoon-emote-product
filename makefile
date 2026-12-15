name: Build Aroma WUPS Plugin (.wps)

on:
  push:
    branches:
      - main
  pull_request:
    branches:
      - main
  workflow_dispatch:

jobs:
  build:
    runs-on: ubuntu-latest
    steps:
      - name: Checkout repository
        uses: actions/checkout@v4
        with:
          submodules: recursive

      - name: Build wut, libwups, and plugin inside devkitPPC container
        run: |
          set -euo pipefail
          docker run --rm \
            -v "${{ github.workspace }}:/workspace" \
            -w /tmp/build_env \
            devkitpro/devkitppc:latest \
            bash -lc '
              set -euo pipefail
              export DEVKITPRO=/opt/devkitpro
              export DEVKITPPC=/opt/devkitpro/devkitPPC
              export PATH="$DEVKITPPC/bin:$PATH"

              git clone --depth=1 https://github.com/devkitPro/wut.git /tmp/wut
              make -C /tmp/wut -j"$(nproc)"
              make -C /tmp/wut install

              git clone --depth=1 https://github.com/wiiu-env/WiiUPluginSystem.git /tmp/wups
              make -C /tmp/wups -j"$(nproc)"
              make -C /tmp/wups install

              echo "--- find .a, Makefiles, and rule files ---"
              find /opt/devkitpro/wups /tmp/wups -type f \( -name "*.a" -o -name "*Makefile*" -o -name "*.mk" -o -name "*rule*" \) | sort

              echo "--- inspect sample Makefile / rules ---"
              for f in $(find /opt/devkitpro/wups /tmp/wups -type f \( -name "*Makefile*" -o -name "*.mk" -o -name "*rule*" \) | sort | head -n 6); do
                echo "===== $f ====="
                cat "$f"
              done

              echo "--- check stub wups.h in workspace ---"
              find /workspace -maxdepth 4 -name "wups.h" 2>/dev/null || true

              cd /workspace
              make -j"$(nproc)"

              echo "--- workspace files after make ---"
              ls -la /workspace
              find /workspace -maxdepth 3 -not -path "*/.*"
            '

      - name: Upload build artifacts
        uses: actions/upload-artifact@v4
        with:
          name: build-outputs
          path: |
            *.wps
            *.elf
            build/*.wps
            build/*.elf
          if-no-files-found: warn
