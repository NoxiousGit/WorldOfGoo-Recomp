# World of Goo Recomp

[Français](README.fr.md) · [Builder 1.0](https://github.com/NoxiousGit/WorldOfGoo-Recomp/releases/tag/v1.0) · [Installation](INSTALL.md) · [Crédits / Credits](CREDITS.md) · [Licence / License](LICENSE)

*Leave a Star if you like this project* 🤩

Native Android ARM64 static recompilation of World of Goo. The portable Windows x64 Builder generates and signs the APK locally from your compatible IPA.

Original ARM64 program and 50 Hz physics, interpolated 60/120 FPS presentation, Hor+ fullscreen, Android interruption handling and Living Launcher LL06.

## Installation

1. Download the [Windows x64 Builder and sources](https://github.com/NoxiousGit/WorldOfGoo-Recomp/releases/tag/v1.0), then verify [SHA256SUMS.txt](SHA256SUMS.txt).
2. Fully extract the archive and run `Start.cmd`.
3. Select the 1.6 (build 105) IPA and an output directory. The Builder prepares missing dependencies.
4. Install the generated APK on Android 11+ ARM64, then import the same IPA in the launcher.

Keep the cache, signing directory and password for updates. Android requires the same key to update an existing installation while preserving its data.

## HD

Generate the optional 1,530-texture HD pack locally from the IPA with Real-ESRGAN, then import its ZIP in the launcher. Fresh inference requires a compatible Vulkan GPU; no CPU fallback is supplied. Verified caches can be reused.

## Compatibility

Available refresh rates depend on the display and driver. Launcher animation stops during gameplay and backgrounding.Some animations retain the cadence of their original texture frames.

Recompilation and Builder sources are available in [Builder](Builder). No game files or signing key are supplied. Unofficial community project; original game rights belong to their respective holders.
