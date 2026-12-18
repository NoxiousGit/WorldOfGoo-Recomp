# World of Goo Recomp · 1.0

[![Android ARM64](https://img.shields.io/badge/Android-ARM64-3DDC84)](https://github.com/NoxiousGit/WorldOfGoo-Recomp/releases/tag/v1.0) [![Builder](https://img.shields.io/badge/Builder-1.0-blue)](https://github.com/NoxiousGit/WorldOfGoo-Recomp/releases/tag/v1.0)

[English](README.md) · [Windows x64 / Sources](https://github.com/NoxiousGit/WorldOfGoo-Recomp/releases/tag/v1.0) · [Installation](INSTALL.fr.md) · [SHA-256](SHA256SUMS.txt) · [Crédits / Credits](CREDITS.fr.md) · [MIT](LICENSE)

## Android ARM64

Le Builder Windows x64 portable produit localement l’APK Android ARM64 depuis votre IPA compatible 1.6, build 105. Il réutilise statiquement la tranche ARM64 originale et adapte les services Darwin/Android.

Version 1.0 acceptée par l’utilisateur sur Galaxy S23+. Physique originale à 50 Hz, présentation interpolée à 60/120 FPS, cadrage Hor+, prolongement contrôlé des décors, corrections des transitions/cinématiques, glyphes/Goo, interruptions Android, HUD/pause et traductions. Les sauvegardes gardent leur format original.

## Living Launcher LL06

Dix Goo décoratifs autour du logo importé, constructions tactiles et gravité. La scène s’adapte à la langue Android avec repli anglais. Elle vise 60 FPS, jusqu’à 120 pendant l’interaction, puis 30 au repos et s’arrête pendant le jeu ou en arrière-plan. Le réglage du jeu reste indépendant.

## HD

Le pack HD IA facultatif contient 1 530 textures : 1 378 x4plus, 137 anime_6B et 15 variantes conservées du logo. Il est généré depuis votre IPA, puis importé séparément. Les originaux restent disponibles en désactivant HD. La résidence HD est bornée à 64 Mio ; la taille brute de tout le pack ne représente pas sa résidence simultanée.

## Installation et Builder

Vérifiez les empreintes de la release, extrayez entièrement le ZIP Windows dans un dossier accessible en écriture et ouvrez Start.cmd. Anglais par défaut, français disponible. Choisissez l’IPA locale compatible et une destination. Les dépendances manquantes sont préparées avec contrôle SHA-256. Conservez BuilderData pour les téléchargements, les caches et la signature persistante. Installez l’APK généré puis importez l’IPA dans le launcher. Générez/importez le pack séparément si souhaité.

Une nouvelle clé ne peut pas mettre à jour une installation signée autrement. Sauvegardez la clé et son mot de passe en privé ; ne désinstallez pas le jeu pour contourner un conflit de signature.

## Compatibilité et limites

Android 11+ ARM64 requis. La nouvelle inférence IA nécessite un GPU/pilote Vulkan compatible ; aucun repli CPU n’est livré. Une génération Vulkan réussie sur le poste de maintenance ne garantit pas tous les GPU. Le cache vérifié est réutilisé et la génération interrompue reprend ses sorties terminées. Les animations à changement de vignette peuvent conserver leur cadence d’origine. Les appareils, pilotes et pertes EGL réelles non couverts restent à qualifier par les futurs utilisateurs ; les défauts ultérieurs relèveront de correctifs.

Aucun IPA, APK personnel, ressource commerciale, pack privé ou clé n’est fourni. Projet communautaire non officiel.
