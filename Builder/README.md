# World of Goo Recomp · 1.0

[![Android ARM64](https://img.shields.io/badge/Android-ARM64-3DDC84)](https://github.com/NoxiousGit/WorldOfGoo-Recomp/releases/tag/v1.0) [![Builder](https://img.shields.io/badge/Builder-1.0-blue)](https://github.com/NoxiousGit/WorldOfGoo-Recomp/releases/tag/v1.0)

[Français](README.fr.md) · [Windows x64 / Sources](https://github.com/NoxiousGit/WorldOfGoo-Recomp/releases/tag/v1.0) · [Installation](INSTALL.md) · [SHA-256](SHA256SUMS.txt) · [Crédits / Credits](CREDITS.md) · [MIT](LICENSE)

## Android ARM64

The portable Windows x64 Builder generates an Android ARM64 APK locally from your compatible 1.6 build 105 IPA. It statically reuses the original ARM64 slice and adapts Darwin/Android services.

Version 1.0 was accepted by the user on Galaxy S23+. It retains original 50 Hz physics, interpolated 60/120 FPS presentation, Hor+ framing, bounded scenery extension, corrected transitions/cinematics and glyphs/Goo, Android interruption handling, HUD/pause, translations and original save compatibility.

## Living Launcher LL06

Ten decorative Goo around the locally imported logo, touch constructions and gravity. The launcher follows Android language with English fallback. It targets 60 FPS, up to 120 during interaction, 30 when idle, and stops during gameplay/backgrounding. Game presentation settings are independent.

## HD

The optional local HD pack contains 1,530 textures: 1,378 x4plus, 137 anime_6B and 15 retained logo variants. Generate it from your IPA and import it separately. Disable HD for original graphics. HD residency is capped at 64 MiB; total decoded pack size is not simultaneous GPU residency.

## Installation and Builder

Verify the release checksums, fully extract the Windows ZIP to a writable folder and run Start.cmd. English is the default; French is available. Choose the supported local IPA and an output directory. Missing dependencies are prepared with SHA-256 checks. Keep BuilderData for downloads, caches and persistent local signing. Install the generated APK, then import your IPA in the launcher. Generate/import the optional pack separately.

A new key cannot update an installation signed by another key. Back up the signing identity privately; do not uninstall the game to work around signing conflicts.

## Compatibility and limitations

Requires Android 11+ ARM64. Fresh AI inference requires a compatible Vulkan GPU/driver; this Builder has no CPU inference fallback. A passing Vulkan run on the maintenance PC does not qualify every GPU. Verified caches are reused and interrupted production resumes completed entries. Texture-frame animations can retain their original cadence. Unobserved devices/drivers and real EGL loss paths remain outside the accepted test scope; later defects will receive patch releases.

No IPA, personal APK, commercial resource, private pack or signing key is supplied. Unofficial community project.
