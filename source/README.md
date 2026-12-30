# Magician & Boa: LinkHub Chess Studio (3DS Homebrew)

A Nintendo 3DS/2DS homebrew chess studio built with `libctru`, `citro2d`, and `devkitARM`, compiled automatically via GitHub Actions into a `.3dsx` binary for the Homebrew Launcher.

## What's Inside
- **Source & Entry Point (`source/`):** C/C++ homebrew modules and `main.c` targeting the ARM11 MPCore (`armv6k`) with hard-float ABI.
- **Study & Play Focus:** Designed around tactical attacking ideas (Mikhail Tal), positional prophylaxis (Anatoly Karpov), and interactive puzzle/training workflows.
- **CI/CD Pipeline (`.github/workflows/build.yml`):** Runs inside `devkitpro/devkitarm:latest` using Linux `LF` endings, `arm-none-eabi-gcc`, `3dsx.specs`, and `3dsxtool`, then uploads `magician-boa-3dsx` as a build artifact.

## Screenshots & Visuals
Swap in real screenshots from your repo or Citra/2DS captures once they're committed:

![Title Screen Placeholder](./docs/title-screen.png)
*Top screen layout and board preview.*

![Analysis View Placeholder](./docs/board-analysis.png)
*Move list, evaluation notes, and controls.*

## Installing on a Modded 2DS / 3DS
1. Download **`magician-boa-3dsx`** from the latest green GitHub Actions run under **Artifacts**.
2. Copy `magician_boa.3dsx` to `sdmc:/3ds/magician_boa/magician_boa.3dsx` on your SD card.
3. Launch it from the Homebrew Launcher.
