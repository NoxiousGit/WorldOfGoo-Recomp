# World of Goo Recomp

[English](README.md) · [Builder 1.0](https://github.com/NoxiousGit/WorldOfGoo-Recomp/releases/tag/v1.0) · [Installation](INSTALL.fr.md) · [Crédits / Credits](CREDITS.fr.md) · [Licence / License](LICENSE)

Recompilation statique native Android ARM64 de World of Goo. Le Builder Windows x64 portable génère et signe l’APK localement depuis votre IPA compatible.

Programme ARM64 original et physique à 50 Hz, présentation interpolée à 60/120 FPS, plein écran Hor+, gestion des interruptions Android et Living Launcher LL06.

## Installation

1. Télécharger [le Builder Windows x64 et les sources](https://github.com/NoxiousGit/WorldOfGoo-Recomp/releases/tag/v1.0), puis vérifier [SHA256SUMS.txt](SHA256SUMS.txt).
2. Extraire entièrement l’archive et ouvrir `Start.cmd`.
3. Choisir l’IPA 1.6 (build 105) et un dossier de sortie. Les dépendances manquantes sont préparées par le Builder.
4. Installer l’APK généré sur Android 11+ ARM64, puis importer la même IPA dans le launcher.

Conserver le cache, le répertoire de signature et son mot de passe pour les mises à jour. Android exige la même clé pour mettre à jour une installation existante sans perdre ses données.

## HD

Générer localement le pack HD facultatif de 1 530 textures depuis l’IPA avec Real-ESRGAN, puis importer son ZIP dans le launcher. Une nouvelle inférence exige un GPU Vulkan compatible ; aucun repli CPU n’est fourni. Les caches vérifiés sont réutilisables.

## Compatibilité

Les cadences proposées dépendent de l’écran et du pilote. Le launcher suspend son animation pendant le jeu et en arrière-plan. Certaines animations conservent la cadence de leurs vignettes originales.

Les sources de recompilation et du Builder sont disponibles dans [Builder](Builder). Aucun fichier du jeu ni clé de signature n’est fourni. Projet communautaire non officiel ; les droits du jeu appartiennent à leurs ayants droit.
