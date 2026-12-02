# Maelstrom

Caméra astronomique APS-C refroidie, bâtie sur le CCD d'un Nikon D40 : un dépôt de matériel (cartes, mécanique), du firmware STM32 de la carte logique et de fichiers tiers.

## Stack

- Seul code du dépôt : le firmware, en C et en assembleur ARM (GCC `arm-none-eabi`), vérifié en Python par émulation (Unicorn, Capstone). La CI (`.gitea/workflows/ci.yml`, job `firmware`) le compile, le vérifie et publie le binaire en artefact du run.
- `1_Board/` : deux cartes v1.1, `Logic-board/` et `Power-board/`, conçues sur OSHWLab (https://oshwlab.com/lordzurp/cam87_redux) ; le dépôt n'en porte que les exports de fabrication (schéma PDF/PNG, vues, STEP, Gerber, BoM, PnP).
- `2_Hardware/` : mécanique en Fusion 360 (`.f3d`) et STEP.
- `4_Firmware/` : le source du firmware STM32F103, reconstruit depuis le binaire cam87 v1.0 de GRIM (`cam87 v1.0.bin`, gardé comme référence), ses scripts de vérification et le gabarit MProg de l'EEPROM du FT2232H ; les binaires produits ne sont pas versionnés. `5_App/` : outils Windows tiers.

## Build

Prérequis : `arm-none-eabi-gcc` et newlib (paquets `gcc-arm-none-eabi` et `libnewlib-arm-none-eabi`). Le binaire sort dans `4_Firmware/build/`.

```sh
make -C 4_Firmware
```

## Test

Prérequis : ceux du build, plus python3 et les modules `unicorn` et `capstone`. La commande compile puis compare le rebuild au binaire d'origine en émulation (séquence et valeurs des écritures périphériques, pas les cycles) ; elle passe sur `RESULT: OK` et le code de sortie 0.

```sh
make -C 4_Firmware && python3 4_Firmware/verify/compare.py
```

## Doc

La doc de chaque partie est le `README.md` de son dossier ; chaque carte a sa fiche `_0-README.txt` dans son sous-dossier de `1_Board/`.

## Conventions

- `README.md`, `9_Assets/`, `LICENSE`, `LICENSE-HARDWARE` et `.github/workflows/zurp-site.yml` sont la vitrine, rédigée par l'org zUrp-Astronomics pour tous ses produits à la fois : un ticket du projet n'y touche pas.
- L'arborescence `0_` à `9_` et le nommage des fichiers de carte sont la norme de l'org, décrite au § 5 du kit : https://github.com/zUrp-Astronomics/.github/blob/main/readme-kit/README.md — s'y référer, ne pas la recopier.

## Gotchas

- Les fichiers de `5_App/` sont des tiers, gardés tels quels : ne pas les modifier, renommer ni réorganiser. Dans `4_Firmware/`, seuls `cam87 v1.0.bin` (la référence de la comparaison) et `cam87.ept` sont des tiers à ne pas modifier ni renommer ; le reste est le code du firmware. Certains tiers n'ont pas de licence connue ; la section « License » du `README.md` liste ces exceptions.
- Les dossiers de `5_App/` restent groupés : chaque exécutable charge ses DLL dans son propre dossier (`FTD2XX.dll` à côté de `MProg.exe`, `ftd2xx.dll` à côté de `viewer cam87.exe`).
- Plusieurs chemins contiennent des espaces (`4_Firmware/cam87 v1.0.bin`, `5_App/MProg 3.5 Release/`, `5_App/Viewer/viewer cam87.exe`) : les citer entre guillemets en shell.
